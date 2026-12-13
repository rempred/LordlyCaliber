#include "app/consumable_step_inspector.h"
#include "app/consumable_tree_dialog.h"
#include "engine/consumable_tree.h"
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QLabel>
#include <QScopedValueRollback>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QVBoxLayout>
#include <algorithm>

namespace lordly {
ConsumableStepInspector::ConsumableStepInspector(Project *project, std::function<void(QJsonObject)> edited)
    : QGroupBox("Step settings"), project_(project), edited_(std::move(edited)) {
    setObjectName("consumableStepInspector");
    auto inspectorLayout = new QVBoxLayout(this);
    stepEmptyHint_ = new QLabel(
        "Select an effect or IF condition in the tree above to edit its parameters, or select a branch to insert a step.");
    stepEmptyHint_->setObjectName("itemStepEmptyHint");
    stepEmptyHint_->setWordWrap(true);
    inspectorLayout->addWidget(stepEmptyHint_);

    stepFormWidget_ = new QWidget;
    stepForm_ = new QFormLayout(stepFormWidget_);
    stepForm_->setContentsMargins(0, 0, 0, 0);
    stepForm_->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    stepKind_ = new QComboBox;
    stepKind_->setObjectName("itemEffectKind");
    stepKindLabel_ = new QLabel("Effect");
    stepForm_->addRow(stepKindLabel_, stepKind_);

    stepChoice_ = new QComboBox;
    stepChoice_->setObjectName("itemEffectChoice");
    stepChoiceLabel_ = new QLabel("Choose");
    stepForm_->addRow(stepChoiceLabel_, stepChoice_);

    stepValue_ = new QSpinBox;
    stepValue_->setObjectName("itemEffectValue");
    stepValue_->setRange(0, 100);
    stepValue_->setKeyboardTracking(false);
    stepForm_->addRow("Threshold", stepValue_);

    stepInvert_ = new QCheckBox("Invert condition (run THEN when false)");
    stepInvert_->setObjectName("itemEffectInvert");
    stepForm_->addRow(stepInvert_);

    stepRandomRange_ = new QCheckBox("Random range");
    stepRandomRange_->setObjectName("itemEffectRandomRange");
    stepForm_->addRow(stepRandomRange_);

    stepLow_ = new QSpinBox;
    stepHigh_ = new QSpinBox;
    for (auto *s : {stepLow_, stepHigh_}) {
        s->setRange(-999, 999);
        s->setKeyboardTracking(false);
    }
    stepLow_->setObjectName("itemEffectMinimum");
    stepHigh_->setObjectName("itemEffectMaximum");
    stepLowLabel_ = new QLabel("Amount");
    stepForm_->addRow(stepLowLabel_, stepLow_);
    stepForm_->addRow("Maximum", stepHigh_);

    stepPercent_ = new QCheckBox("Percentage of maximum HP");
    stepPercent_->setObjectName("itemEffectPercent");
    stepForm_->addRow(stepPercent_);

    stepHelp_ = new QLabel;
    stepHelp_->setWordWrap(true);
    stepForm_->addRow(stepHelp_);

    inspectorLayout->addWidget(stepFormWidget_);
    connect(stepKind_, &QComboBox::activated, this, [this] { editSelectedStep(true); });
    connect(stepChoice_, &QComboBox::activated, this, [this] { editSelectedStep(false); });
    connect(stepValue_, &QSpinBox::valueChanged, this, [this] {
        if (!stepBusy_)
            editSelectedStep(false);
    });
    connect(stepInvert_, &QCheckBox::toggled, this, [this] {
        if (!stepBusy_)
            editSelectedStep(false);
    });
    connect(stepRandomRange_, &QCheckBox::toggled, this, [this](bool range) {
        if (stepBusy_)
            return;
        if (range) {
            rangeStickyItem_ = selected_;
            rangeStickyId_ = identity_;
            const QScopedValueRollback<bool> guard(stepBusy_, true);
            stepHigh_->setValue(stepLow_->value());
            stepLowLabel_->setText("Minimum");
            stepForm_->setRowVisible(stepHigh_, true);
            return;
        }
        rangeStickyItem_ = -1;
        rangeStickyId_ = -1;
        {
            const QScopedValueRollback<bool> guard(stepBusy_, true);
            stepLowLabel_->setText("Amount");
            stepForm_->setRowVisible(stepHigh_, false);
        }
        editSelectedStep(false);
    });
    connect(stepLow_, &QSpinBox::valueChanged, this, [this] {
        if (stepBusy_)
            return;
        if (stepRandomRange_->isChecked() && stepHigh_->value() < stepLow_->value()) {
            const QSignalBlocker block(stepHigh_);
            stepHigh_->setValue(stepLow_->value());
        }
        editSelectedStep(false);
    });
    connect(stepHigh_, &QSpinBox::valueChanged, this, [this] {
        if (stepBusy_)
            return;
        if (stepRandomRange_->isChecked() && stepLow_->value() > stepHigh_->value()) {
            const QSignalBlocker block(stepLow_);
            stepLow_->setValue(stepHigh_->value());
        }
        editSelectedStep(false);
    });
    connect(stepPercent_, &QCheckBox::toggled, this, [this](bool checked) {
        if (stepBusy_)
            return;
        {
            QScopedValueRollback<bool> guard(stepBusy_, true);
            const auto bounds =
                ConsumableTree::amountRange(stepKind_->currentData().toString(), checked);
            stepLow_->setRange(bounds.first, bounds.second);
            stepHigh_->setRange(bounds.first, bounds.second);
        }
        editSelectedStep(false);
    });
}

void ConsumableStepInspector::select(int item, int identity, const QJsonObject &node) {
    const QScopedValueRollback<bool> guard(stepBusy_, true);
    selected_ = item;
    identity_ = identity;
    node_ = node;
    const bool active = !node.isEmpty();
    const bool condition = node["type"] == "if";
    stepEmptyHint_->setVisible(!active);
    stepFormWidget_->setVisible(active);
    setTitle(!active     ? "Step settings"
                             : condition ? "Selected IF condition"
                                         : "Selected effect");
    if (!active)
        return;

    const auto fields = condition ? node["condition"].toObject() : node;
    stepKind_->clear();
    if (condition) {
        for (const auto &key :
             {"alive", "dead", "injured", "petrified", "ordinary", "soldier", "hpPercent", "class",
              "fatigue", "alignment", "luck", "army", "map", "retail"})
            stepKind_->addItem(ConsumableTree::conditions().value(key), QString(key));
    } else {
        for (const auto &key :
             {"heal", "fatigue", "cure", "revive", "level", "maxHp", "strength", "vitality",
              "intelligence", "mentality", "agility", "dexterity", "alignment", "luck"})
            stepKind_->addItem(ConsumableTree::actions().value(key), QString(key));
    }
    const auto type = fields["type"].toString();
    stepKind_->setCurrentIndex(std::max(0, stepKind_->findData(type)));
    stepKindLabel_->setText(condition ? "Condition check" : "Effect");

    const bool pick = condition && (type == "class" || type == "retail");
    stepChoice_->clear();
    stepChoiceLabel_->setText(type == "class" ? "Class" : "Original item");
    stepForm_->setRowVisible(stepChoice_, pick);
    if (pick) {
        const auto table = type == "class" ? Table::Classes : Table::Consumables;
        for (const auto &r : project_->records(table))
            if (type == "class" || ConsumableTree::supported(r.id))
                stepChoice_->addItem(QString("%1 · %2").arg(r.id).arg(r.name.simplified()), r.id);
        stepChoice_->setCurrentIndex(std::max(0, stepChoice_->findData(fields["value"].toInt(1))));
    }

    const bool hasThreshold =
        condition && !pick &&
        QStringList{"hpPercent", "fatigue", "alignment", "luck"}.contains(type);
    stepForm_->setRowVisible(stepValue_, hasThreshold);
    stepValue_->setSuffix(type == "hpPercent" ? " %" : "");
    stepValue_->setValue(fields["value"].toInt(type == "hpPercent" ? 50 : 1));

    stepForm_->setRowVisible(stepInvert_, condition);
    stepInvert_->setChecked(fields["not"].toBool());

    const bool numeric = !condition && type != "cure";
    const auto bounds = ConsumableTree::amountRange(type, fields["percent"].toBool());
    stepLow_->setRange(bounds.first, bounds.second);
    stepHigh_->setRange(bounds.first, bounds.second);
    stepLow_->setValue(fields["minimum"].toInt(1));
    stepHigh_->setValue(fields["maximum"].toInt(stepLow_->value()));
    const bool stickyRange =
        (rangeStickyItem_ == selected_ && rangeStickyId_ == identity_);
    const bool isRange = (stepLow_->value() != stepHigh_->value()) || stickyRange;
    stepRandomRange_->setChecked(isRange);
    stepLowLabel_->setText(isRange ? "Minimum" : "Amount");
    stepForm_->setRowVisible(stepRandomRange_, numeric);
    stepForm_->setRowVisible(stepLow_, numeric);
    stepForm_->setRowVisible(stepHigh_, numeric && isRange);

    const bool canPercent = !condition && (type == "heal" || type == "revive");
    stepForm_->setRowVisible(stepPercent_, canPercent);
    stepPercent_->setChecked(fields["percent"].toBool());

    if (condition) {
        const QString preview = consumableStepLabel(*project_, node);
        stepHelp_->setText(
            (type == "retail"
                 ? "Checks: " + ConsumableTree::retailUse(fields["value"].toInt(selected_)) + "\n"
                 : QString()) +
            "Evaluates as: " + preview +
            "\nTHEN runs when true. ELSE runs when false.");
    } else if (type == "cure") {
        stepHelp_->setText("Removes petrification. Click “Wrap in IF” above to add a condition.");
    } else if (type == "level") {
        stepHelp_->setText(
            "Uses the character's current class growth, up to level 99. Click “Wrap in IF” above to add a condition.");
    } else {
        stepHelp_->setText(
            "Tip: Click “Wrap in IF” above to make this effect run only under a condition.");
    }
}

void ConsumableStepInspector::editSelectedStep(bool changeKind) {
    if (stepBusy_ || node_.isEmpty())
        return;
    auto node = node_;
    const bool cond = node["type"] == "if";
    const auto type = stepKind_->currentData().toString();
    auto f = changeKind ? (cond ? ConsumableTree::condition(type) : ConsumableTree::action(type))
                        : (cond ? node["condition"].toObject() : node);
    if (!changeKind) {
        if (cond) {
            f["not"] = stepInvert_->isChecked();
            if (type == "class" || type == "retail")
                f["value"] = stepChoice_->currentData().toInt();
            else
                f["value"] = stepValue_->value();
        } else {
            const int lo = stepLow_->value();
            const int hi = stepRandomRange_->isChecked() ? std::max(lo, stepHigh_->value()) : lo;
            f["minimum"] = lo;
            f["maximum"] = hi;
            if (type == "heal" || type == "revive")
                f["percent"] = stepPercent_->isChecked();
        }
    }
    if (cond)
        node["condition"] = f;
    else
        node = f;
    edited_(node);
}
} // namespace lordly
