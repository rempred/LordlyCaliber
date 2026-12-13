#pragma once
#include <QComboBox>
#include <QLabel>
#include <QLayout>
#include <QSpinBox>
namespace lordly::attack_controls {
inline QLabel *note(const QString &value, QLayout *layout = nullptr) {
    auto label = new QLabel(value);
    label->setWordWrap(true);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::LinksAccessibleByMouse);
    if (layout)
        layout->addWidget(label);
    return label;
}
inline QComboBox *choices(const QMap<int, QString> &values, const char *name) {
    auto box = new QComboBox;
    box->setObjectName(name);
    for (auto it = values.begin(); it != values.end(); ++it)
        box->addItem(it.value(), it.key());
    box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    box->setMinimumContentsLength(18);
    return box;
}
inline void choose(QComboBox *box, int value) {
    if (box->findData(value) < 0)
        box->addItem(QString("Unknown ID %1 (preserved)").arg(value), value);
    box->setCurrentIndex(box->findData(value));
}
inline QSpinBox *spin(const char *name, int min, int max, const QString &suffix = {}) {
    auto box = new QSpinBox;
    box->setObjectName(name);
    box->setRange(min, max);
    box->setKeyboardTracking(false);
    box->setSuffix(suffix);
    return box;
}
inline QSpinBox *number(const char *name, int min, int max, int initial) {
    auto box = spin(name, min, max);
    box->setValue(initial);
    return box;
}
} // namespace lordly::attack_controls
