#include "app/consumable_amount_editor.h"
#include "app/consumable_edit_session.h"
#include "app/pending_edits.h"
#include <QCheckBox>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QSpinBox>
#include <QVBoxLayout>

namespace lordly {
ConsumableAmountEditor::ConsumableAmountEditor(ConsumableEditSession &session, QLabel *notice)
    : QGroupBox("Original ROM values"), session_(session), notice_(notice) {
    auto originalLayout = new QVBoxLayout(this);
    auto form = new QFormLayout;
    minimumLabel_ = new QLabel;
    maximumLabel_ = new QLabel("Maximum");
    minimum_ = new QSpinBox;
    maximum_ = new QSpinBox;
    minimum_->setObjectName("effectMinimum");
    maximum_->setObjectName("effectMaximum");
    form->addRow(minimumLabel_, minimum_);
    form->addRow(maximumLabel_, maximum_);
    originalLayout->addLayout(form);
    description_ = new QCheckBox("Update the HP amount in the description");
    description_->setObjectName("effectUpdateDescription");
    description_->setChecked(true);
    originalLayout->addWidget(description_);
    apply_ = new QPushButton("Apply effect");
    restore_ = new QPushButton("Restore loaded effect");
    apply_->setObjectName("effectApply");
    restore_->setObjectName("effectRestore");
    discard_ = new QPushButton("Discard pending effect");
    discard_->setObjectName("effectDiscard");
    originalLayout->addWidget(apply_);
    originalLayout->addWidget(discard_);
    originalLayout->addWidget(restore_);
    originalNote_ = new QLabel;
    originalNote_->setWordWrap(true);
    originalLayout->addWidget(originalNote_);

    pending_ = new PendingEdits(this);
    pending_->entries = [this] {
        QVector<PendingEdit> entries;
        for (int id : session_.drafts().keys())
            entries.append({"Consumable effect · " +
                                session_.project().record(Table::Consumables, id).name.simplified(),
                            {"consumables", id, -1, "section:Effects"}, EditStatusKind::Pending,
                            "Amount", "Apply or discard the edited effect values.", minimum_});
        return entries;
    };
    pending_->validate = [this] {
        session_.draftCandidate();
        return QString{};
    };
    pending_->apply = [this] { return apply(-1); };
    pending_->discard = [this] {
        session_.discard();
        refresh();
        pending_->notify();
    };
    for (auto spin : {minimum_, maximum_}) {
        spin->setKeyboardTracking(false);
        connect(spin, &QSpinBox::valueChanged, this, [this] { rememberDraft(); });
    }
    connect(description_, &QCheckBox::toggled, this, [this] { rememberDraft(); });
    connect(discard_, &QPushButton::clicked, this, [this] {
        session_.discard(selected_);
        refresh();
        pending_->notify();
    });
    connect(apply_, &QPushButton::clicked, this, [this] { apply(selected_); });
    connect(restore_, &QPushButton::clicked, this, [this] { apply(selected_, true); });
}

void ConsumableAmountEditor::select(int item, bool advanced) {
    selected_ = item;
    advanced_ = advanced;
    refresh();
}

void ConsumableAmountEditor::refresh() {
    const QScopedValueRollback<bool> guard(refreshing_, true);
    definition_ = {};
    for (const auto &entry : ConsumableEffects::definitions()) {
        const auto def = entry.toObject();
        if (def["itemIds"].toArray().contains(selected_)) {
            definition_ = def;
            break;
        }
    }
    const bool custom = session_.project().consumableEffects()->trees().contains(QString::number(selected_));
    const auto &drafts = session_.drafts();
    const bool supported = !definition_.isEmpty() && (!custom || drafts.contains(selected_));
    setVisible(supported && (advanced_ || drafts.contains(selected_)));
    if (!drafts.contains(selected_) && selected_ != previousItem_)
        description_->setChecked(true);
    previousItem_ = selected_;
    minimum_->setVisible(supported);
    minimumLabel_->setVisible(supported);
    const bool range = supported && definition_["kind"] == "range";
    maximum_->setVisible(range);
    maximumLabel_->setVisible(range);
    description_->setVisible(supported && selected_ >= 1 && selected_ <= 3);
    apply_->setVisible(supported);
    restore_->setVisible(supported);
    apply_->setEnabled(supported);
    restore_->setEnabled(supported);
    notice_->clear();
    discard_->hide();
    if (!supported)
        return;
    const auto values =
        session_.project().consumableEffects()->models()[definition_["key"].toString()].toObject();
    minimumLabel_->setText(range ? "Minimum" : "Amount");
    for (auto spin : {minimum_, maximum_})
        spin->setRange(definition_["domainMin"].toInt(), definition_["domainMax"].toInt());
    minimum_->setValue(values[range ? "minimum" : "magnitude"].toInt());
    maximum_->setValue(values["maximum"].toInt());
    originalNote_->clear();
    if (selected_ >= 11 && selected_ <= 16)
        originalNote_->setText("This range is shared by all six stat boosters (items 11 to 16).");
    else if (selected_ >= 1 && selected_ <= 3)
        originalNote_->setText(
            "Zero consumes the item without healing. The description update changes "
            "only one recognizable HP amount. Custom wording is preserved.");
    if (custom)
        originalNote_->setText("This draft changes the original ROM values. The authored tree stays independent.");
    if (drafts.contains(selected_)) {
        const auto &draft = drafts[selected_];
        minimum_->setValue(draft.values[range ? "minimum" : "magnitude"].toInt());
        maximum_->setValue(draft.values["maximum"].toInt());
        description_->setChecked(draft.description);
        discard_->show();
        notice_->setText(
            draft.source == values
                ? "Pending effect changes. Apply or Discard. Switching items retains this draft."
                : "The saved effect changed while this draft was pending. Discard this draft and edit the current values, or undo that other change first.");
    }
}

void ConsumableAmountEditor::rememberDraft() {
    if (refreshing_ || definition_.isEmpty())
        return;
    const auto key = definition_["key"].toString();
    const QJsonObject values =
        definition_["kind"] == "range"
            ? QJsonObject{{"minimum", minimum_->value()}, {"maximum", maximum_->value()}}
            : QJsonObject{{"magnitude", minimum_->value()}};
    session_.remember(selected_, key, values, description_->isChecked());
    refresh();
    pending_->notify();
}

bool ConsumableAmountEditor::apply(int item, bool restore) {
    try {
        if (restore)
            session_.restoreAmount(item, definition_["key"].toString(), description_->isChecked());
        else
            session_.apply(item);
        refresh();
        pending_->notify();
        return true;
    } catch (const std::exception &error) {
        notice_->setText(QString::fromUtf8(error.what()));
        return false;
    }
}
} // namespace lordly
