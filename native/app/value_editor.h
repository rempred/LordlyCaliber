#pragma once
#include "engine/project.h"
#include <QCheckBox>
#include <QComboBox>
#include <QHBoxLayout>
#include <QSignalBlocker>
#include <QSpinBox>
#include <functional>
namespace lordly {
// Numeric storage remains visible alongside human-readable choices, including
// unknown values retained from a modified source ROM.
class ValueEditor : public QWidget {
  public:
    ValueEditor(const Field &field, const QJsonObject &catalog, std::function<void(int)> edited,
                QWidget *parent = nullptr)
        : QWidget(parent), choiceKey_(field.choices), sameClassDefault_(field.key == "classCopyMatch") {
        auto layout = new QHBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        if (field.bits == 1 && !field.signedValue && field.choices.isEmpty()) {
            check_ = new QCheckBox;
            check_->setObjectName(field.key + "Check");
            layout->addWidget(check_);
            layout->addStretch();
            connect(check_, &QCheckBox::toggled, this,
                    [edited](bool on) { edited(on ? 1 : 0); });
            return;
        }
        spin_ = new QSpinBox;
        spin_->setRange(field.minimum(), field.maximum());
        spin_->setKeyboardTracking(false);
        layout->addWidget(spin_);
        auto labels = catalog[field.choices].toObject();
        if (sameClassDefault_) labels["0"] = "Same as this class";
        labels_ = labels;
        if (!labels.isEmpty()) {
            choice_ = new QComboBox;
            choice_->setMinimumContentsLength(12);
            choice_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
            QMap<int, QString> sorted;
            for (auto it = labels.begin(); it != labels.end(); ++it) {
                bool ok = false;
                auto id = it.key().toInt(&ok);
                if (ok && it.value().isString() && id >= field.minimum() && id <= field.maximum())
                    sorted[id] = it.value().toString().simplified();
            }
            for (auto it = sorted.begin(); it != sorted.end(); ++it)
                choice_->addItem(it.value(), it.key());
            layout->addWidget(choice_, 1);
            connect(choice_, &QComboBox::currentIndexChanged, this, [this] {
                if (choice_->currentIndex() >= 0) {
                    if (choice_->currentData().toInt() == -1 && create_) {
                        syncChoice(spin_->value()); create_(); return;
                    }
                    spin_->setValue(choice_->currentData().toInt());
                }
            });
        }
        connect(spin_, &QSpinBox::valueChanged, this, [this, edited](int value) {
            syncChoice(value);
            edited(value);
        });
    }
    void setCreateChoice(const QString &label, std::function<void()> create) {
        create_=std::move(create);createLabel_=label;
        if(choice_){QSignalBlocker block(choice_);choice_->addItem(label,-1);}
    }
    void setValue(int value) {
        if (check_) {
            QSignalBlocker block(check_);
            check_->setChecked(value != 0);
            return;
        }
        QSignalBlocker block(spin_);
        spin_->setValue(value);
        syncChoice(value);
    }
    void setChoices(const QJsonObject &catalog) {
        if (!choice_ || !spin_)
            return;
        auto labels = catalog[choiceKey_].toObject();
        if (sameClassDefault_) labels["0"] = "Same as this class";
        if (labels == labels_)
            return;
        labels_ = labels;
        QSignalBlocker block(choice_);
        choice_->clear();
        QMap<int, QString> sorted;
        for (auto it = labels.begin(); it != labels.end(); ++it) {
            bool ok = false;
            const auto id = it.key().toInt(&ok);
            if (ok && it.value().isString() && id >= spin_->minimum() && id <= spin_->maximum())
                sorted[id] = it.value().toString().simplified();
        }
        for (auto it = sorted.begin(); it != sorted.end(); ++it)
            choice_->addItem(it.value(), it.key());
        if (create_) choice_->addItem(createLabel_,-1);
        syncChoice(spin_->value());
    }

  private:
    void syncChoice(int value) {
        if (!choice_)
            return;
        QSignalBlocker block(choice_);
        auto index = choice_->findData(value);
        if (index < 0) {
            choice_->addItem(QString("Unmapped value %1").arg(value), value);
            index = choice_->count() - 1;
        }
        choice_->setCurrentIndex(index);
    }
    QSpinBox *spin_ = nullptr;
    QCheckBox *check_ = nullptr;
    QComboBox *choice_ = nullptr;
    std::function<void()> create_;
    QString createLabel_;
    QString choiceKey_;
    bool sameClassDefault_ = false;
    QJsonObject labels_;
};
} // namespace lordly
