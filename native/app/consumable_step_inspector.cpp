#include "app/consumable_step_inspector.h"
#include "app/consumable_tree_dialog.h"
#include "engine/consumable_tree.h"
#include "engine/event_script.h"
#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QFont>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QScopedValueRollback>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStandardItem>
#include <QStandardItemModel>
#include <QVBoxLayout>
#include <algorithm>

namespace lordly {
namespace {
void addCategoryHeader(QComboBox *combo, const QString &title) {
    auto *model = qobject_cast<QStandardItemModel *>(combo->model());
    if (!model)
        return;
    auto *item = new QStandardItem(title);
    item->setFlags(Qt::NoItemFlags);
    QFont f = item->font();
    f.setBold(true);
    item->setFont(f);
    item->setForeground(QColor("#6b553b"));
    item->setBackground(QColor("#efe4cc"));
    model->appendRow(item);
}
} // namespace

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
    stepKind_->setMaxVisibleItems(20);
    stepKindLabel_ = new QLabel("Effect");
    stepForm_->addRow(stepKindLabel_, stepKind_);

    stepChoice_ = new QComboBox;
    stepChoice_->setObjectName("itemEffectChoice");
    stepChoice_->setMaxVisibleItems(18);
    stepChoiceLabel_ = new QLabel("Choose");
    stepForm_->addRow(stepChoiceLabel_, stepChoice_);

    stepFlagState_ = new QComboBox;
    stepFlagState_->setObjectName("itemEffectFlagState");
    stepFlagState_->addItem("Set ON (1)", 1);
    stepFlagState_->addItem("Clear OFF (0)", 0);
    stepForm_->addRow("Flag state", stepFlagState_);

    stepItemCount_ = new QSpinBox;
    stepItemCount_->setObjectName("itemEffectItemCount");
    stepItemCount_->setRange(1, 99);
    stepItemCount_->setKeyboardTracking(false);
    stepForm_->addRow("Quantity", stepItemCount_);

    stepTimeMode_ = new QComboBox;
    stepTimeMode_->setObjectName("itemEffectTimeMode");
    stepTimeMode_->addItem("Set exact hour (00:00 to 23:00)", 0);
    stepTimeMode_->addItem("Advance clock by +hours (1 to 23)", 1);
    stepForm_->addRow("Clock action", stepTimeMode_);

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
        s->setRange(-30000, 30000);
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
    stepHelp_->setStyleSheet("QLabel { color:#5a4631; font-size:11px; }");
    stepForm_->addRow(stepHelp_);

    inspectorLayout->addWidget(stepFormWidget_);
    connect(stepKind_, &QComboBox::activated, this, [this] {
        if (!stepKind_->currentData().toString().isEmpty())
            editSelectedStep(true);
    });
    connect(stepChoice_, &QComboBox::activated, this, [this] {
        if (!stepBusy_)
            editSelectedStep(false);
    });
    connect(stepFlagState_, &QComboBox::activated, this, [this] {
        if (!stepBusy_)
            editSelectedStep(false);
    });
    connect(stepTimeMode_, &QComboBox::activated, this, [this] {
        if (stepBusy_)
            return;
        const bool adv = stepTimeMode_->currentData().toInt() != 0;
        {
            QScopedValueRollback<bool> guard(stepBusy_, true);
            stepLow_->setRange(adv ? 1 : 0, 23);
            if (adv && stepLow_->value() < 1)
                stepLow_->setValue(6);
            stepLowLabel_->setText(adv ? "Hours to advance" : "Hour (0 to 23)");
        }
        editSelectedStep(false);
    });
    connect(stepItemCount_, &QSpinBox::valueChanged, this, [this] {
        if (!stepBusy_)
            editSelectedStep(false);
    });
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
    const auto type = fields["type"].toString();
    stepKind_->clear();

    QString helpDetail;
    if (condition) {
        QString lastCat;
        for (const auto &meta : ConsumableTree::conditionCatalog()) {
            if (meta.category != lastCat) {
                addCategoryHeader(stepKind_, meta.category);
                lastCat = meta.category;
            }
            stepKind_->addItem("  " + meta.name, meta.type);
            if (meta.type == type)
                helpDetail = meta.help;
        }
    } else {
        QString lastCat;
        for (const auto &meta : ConsumableTree::effectCatalog()) {
            if (meta.category != lastCat) {
                addCategoryHeader(stepKind_, meta.category);
                lastCat = meta.category;
            }
            stepKind_->addItem("  " + meta.name, meta.type);
            if (meta.type == type)
                helpDetail = meta.help;
        }
    }
    stepKind_->setCurrentIndex(std::max(0, stepKind_->findData(type)));
    stepKindLabel_->setText(condition ? "Condition check" : "Effect");

    const bool condPick =
        condition && (type == "class" || type == "retail" || type == "element" ||
                      type == "gender" || type == "storyFlag");
    const bool effectPick =
        !condition && (type == "setElement" || type == "changeClass" ||
                       type == "setStoryFlag" || type == "grantItem");
    const bool showChoice = condPick || effectPick;
    stepChoice_->clear();
    stepChoice_->setEditable(false);
    stepForm_->setRowVisible(stepChoice_, showChoice);
    if (showChoice) {
        const int curVal = condition ? fields["value"].toInt(1) : fields["minimum"].toInt(1);
        if (type == "class" || type == "changeClass") {
            stepChoiceLabel_->setText("Class");
            stepChoice_->setEditable(true);
            stepChoice_->setInsertPolicy(QComboBox::NoInsert);
            for (const auto &r : project_->records(Table::Classes))
                if (r.id >= 1)
                    stepChoice_->addItem(QString("%1 · %2").arg(r.id).arg(r.name.simplified()), r.id);
        } else if (type == "retail") {
            stepChoiceLabel_->setText("Original item");
            for (const auto &r : project_->records(Table::Consumables))
                if (ConsumableTree::supported(r.id) && r.id < 45)
                    stepChoice_->addItem(QString("%1 · %2").arg(r.id).arg(r.name.simplified()), r.id);
        } else if (type == "grantItem") {
            stepChoiceLabel_->setText("Consumable");
            stepChoice_->setEditable(true);
            stepChoice_->setInsertPolicy(QComboBox::NoInsert);
            for (const auto &r : project_->records(Table::Consumables))
                if (r.id >= 1 && r.id <= 254 && !project_->contentDeleted("consumables", r.id))
                    stepChoice_->addItem(QString("%1 · %2").arg(r.id).arg(r.name.simplified()), r.id);
        } else if (type == "element" || type == "setElement") {
            stepChoiceLabel_->setText("Element");
            const auto names = ConsumableTree::elementNames();
            for (int i = 0; i < names.size(); ++i)
                stepChoice_->addItem(names[i], i);
        } else if (type == "gender") {
            stepChoiceLabel_->setText("Body type");
            const auto names = ConsumableTree::genderNames();
            for (int i = 0; i < names.size(); ++i)
                stepChoice_->addItem(names[i], i);
        } else if (type == "storyFlag" || type == "setStoryFlag") {
            stepChoiceLabel_->setText("Story flag");
            stepChoice_->setEditable(true);
            stepChoice_->setInsertPolicy(QComboBox::NoInsert);
            if (project_->sceneEvents()) {
                const auto all = project_->sceneEvents()->flagChoices(-1);
                for (auto it = all.cbegin(); it != all.cend(); ++it)
                    stepChoice_->addItem(QString("%1 [%2]").arg(it.value()).arg(it.key()), it.key());
            } else {
                for (int fid = 0; fid < 256; ++fid)
                    stepChoice_->addItem(QString("%1 [%2]").arg(EventScript::flagName(fid)).arg(fid), fid);
            }
        }
        if (stepChoice_->findData(curVal) < 0)
            stepChoice_->addItem(QString("ID %1").arg(curVal), curVal);
        stepChoice_->setCurrentIndex(std::max(0, stepChoice_->findData(curVal)));
        if (stepChoice_->isEditable() && stepChoice_->completer()) {
            stepChoice_->lineEdit()->setCursorPosition(0);
            stepChoice_->completer()->setFilterMode(Qt::MatchContains);
            stepChoice_->completer()->setCaseSensitivity(Qt::CaseInsensitive);
        }
    }

    const bool isSetFlag = !condition && type == "setStoryFlag";
    stepForm_->setRowVisible(stepFlagState_, isSetFlag);
    if (isSetFlag) {
        const int fv = fields.contains("flagValue") ? fields["flagValue"].toInt(1) : 1;
        stepFlagState_->setCurrentIndex(fv ? 0 : 1);
    }

    const bool isGrantItem = !condition && type == "grantItem";
    stepForm_->setRowVisible(stepItemCount_, isGrantItem);
    if (isGrantItem)
        stepItemCount_->setValue(fields["count"].toInt(1));

    const bool isChangeTime = !condition && type == "changeTime";
    stepForm_->setRowVisible(stepTimeMode_, isChangeTime);
    if (isChangeTime)
        stepTimeMode_->setCurrentIndex(fields["advance"].toBool() ? 1 : 0);

    bool hasThreshold = false;
    int tMin = 0, tMax = 100;
    if (condition && !showChoice) {
        for (const auto &m : ConsumableTree::conditionCatalog()) {
            if (m.type == type && m.hasValue) {
                hasThreshold = true;
                tMin = m.minVal;
                tMax = m.maxVal;
                break;
            }
        }
    }
    stepForm_->setRowVisible(stepValue_, hasThreshold);
    if (hasThreshold) {
        stepValue_->setRange(tMin, tMax);
        stepValue_->setSuffix((type == "hpPercent" || type == "randomChance") ? " %" : "");
        stepValue_->setValue(fields["value"].toInt(type == "hpPercent" || type == "randomChance" ? 50 : 1));
    }

    stepForm_->setRowVisible(stepInvert_, condition);
    stepInvert_->setChecked(fields["not"].toBool());

    const bool noAmount =
        condition || type == "cure" || type == "fullRestore" || type == "refillSoldiers" || effectPick;
    const bool allowRange = !noAmount && type != "setAlignment" && type != "setLuck" && type != "changeTime";
    const auto bounds = ConsumableTree::amountRange(type, fields["percent"].toBool());
    if (isChangeTime) {
        const bool adv = fields["advance"].toBool();
        stepLow_->setRange(adv ? 1 : 0, 23);
        stepHigh_->setRange(adv ? 1 : 0, 23);
    } else {
        stepLow_->setRange(bounds.first, bounds.second);
        stepHigh_->setRange(bounds.first, bounds.second);
    }
    stepLow_->setValue(fields["minimum"].toInt(1));
    stepHigh_->setValue(fields["maximum"].toInt(stepLow_->value()));
    const bool stickyRange =
        allowRange && (rangeStickyItem_ == selected_ && rangeStickyId_ == identity_);
    const bool isRange = allowRange && ((stepLow_->value() != stepHigh_->value()) || stickyRange);
    stepRandomRange_->setChecked(isRange);
    stepLowLabel_->setText(
        isChangeTime ? (fields["advance"].toBool() ? "Hours to advance" : "Hour (0 to 23)")
        : isRange    ? "Minimum"
                     : "Amount");
    stepForm_->setRowVisible(stepRandomRange_, allowRange);
    stepForm_->setRowVisible(stepLow_, !noAmount);
    stepForm_->setRowVisible(stepHigh_, allowRange && isRange);

    const bool canPercent = !condition && (type == "heal" || type == "revive" || type == "drainHp");
    stepForm_->setRowVisible(stepPercent_, canPercent);
    stepPercent_->setChecked(fields["percent"].toBool());

    if (condition) {
        const QString preview = consumableStepLabel(*project_, node);
        stepHelp_->setText(
            (type == "retail"
                 ? "Checks: " + ConsumableTree::retailUse(fields["value"].toInt(selected_)) + "\n"
                 : helpDetail.isEmpty() ? QString{} : helpDetail + "\n") +
            "Evaluates as: " + preview +
            "\nTHEN runs when true. ELSE runs when false.");
    } else {
        stepHelp_->setText(
            (helpDetail.isEmpty() ? QString{} : helpDetail + "\n") +
            "Tip: Click \"Wrap in IF\" above to make this effect run only under a condition.");
    }
}

void ConsumableStepInspector::editSelectedStep(bool changeKind) {
    if (stepBusy_ || node_.isEmpty())
        return;
    auto node = node_;
    const bool cond = node["type"] == "if";
    const auto type = stepKind_->currentData().toString();
    if (type.isEmpty())
        return;
    auto f = changeKind ? (cond ? ConsumableTree::condition(type) : ConsumableTree::action(type))
                        : (cond ? node["condition"].toObject() : node);
    if (!changeKind) {
        if (cond) {
            f["not"] = stepInvert_->isChecked();
            if (type == "class" || type == "retail" || type == "element" ||
                type == "gender" || type == "storyFlag") {
                f["value"] = stepChoice_->currentData().toInt();
            } else {
                f["value"] = stepValue_->value();
            }
        } else {
            if (type == "setElement" || type == "changeClass" ||
                type == "setStoryFlag" || type == "grantItem") {
                const int val = stepChoice_->currentData().toInt();
                f["minimum"] = val;
                f["maximum"] = val;
                if (type == "setStoryFlag")
                    f["flagValue"] = stepFlagState_->currentData().toInt();
                else if (type == "grantItem")
                    f["count"] = stepItemCount_->value();
            } else if (type == "changeTime") {
                const bool adv = stepTimeMode_->currentData().toInt() != 0;
                const int hr = std::clamp(stepLow_->value(), adv ? 1 : 0, 23);
                f["advance"] = adv;
                f["minimum"] = hr;
                f["maximum"] = hr;
            } else if (type == "cure" || type == "fullRestore" || type == "refillSoldiers") {
                f["minimum"] = 1;
                f["maximum"] = 1;
            } else {
                const int lo = stepLow_->value();
                const int hi =
                    (stepRandomRange_->isVisible() && stepRandomRange_->isChecked())
                        ? std::max(lo, stepHigh_->value())
                        : lo;
                f["minimum"] = lo;
                f["maximum"] = hi;
                if (type == "heal" || type == "revive" || type == "drainHp")
                    f["percent"] = stepPercent_->isChecked();
            }
        }
    }
    if (cond)
        node["condition"] = f;
    else
        node = f;
    edited_(node);
}
} // namespace lordly
