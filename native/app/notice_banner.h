#pragma once
#include <QLabel>
#include <QScrollArea>
#include <QStyle>
#include <QVariant>
#include <QWidget>

namespace lordly {

enum class NoticeSeverity { None, Info, Success, Warning, Error };

inline const char *noticeSeverityKey(NoticeSeverity severity) {
    switch (severity) {
    case NoticeSeverity::Error:
        return "error";
    case NoticeSeverity::Warning:
        return "warning";
    case NoticeSeverity::Success:
        return "success";
    case NoticeSeverity::Info:
        return "info";
    case NoticeSeverity::None:
        return "";
    }
    return "";
}

inline void ensureLabelVisibleInScrollArea(QWidget *widget) {
    if (!widget)
        return;
    for (QWidget *parent = widget->parentWidget(); parent; parent = parent->parentWidget()) {
        if (auto *scroll = qobject_cast<QScrollArea *>(parent)) {
            scroll->ensureWidgetVisible(widget, 16, 16);
            break;
        }
    }
}

inline void setNotice(QLabel *label, NoticeSeverity severity, const QString &text,
                      QWidget *focusTarget = nullptr) {
    if (!label)
        return;
    const QString trimmed = text.trimmed();
    const NoticeSeverity effective = trimmed.isEmpty() ? NoticeSeverity::None : severity;
    const QString key = QString::fromLatin1(noticeSeverityKey(effective));
    if (label->property("noticeSeverity").toString() != key) {
        label->setProperty("noticeSeverity", key);
        if (auto *style = label->style()) {
            style->unpolish(label);
            style->polish(label);
        }
        label->update();
    }
    label->setText(text);
    if (effective == NoticeSeverity::Error || effective == NoticeSeverity::Warning) {
        if (label->parentWidget())
            label->show();
        ensureLabelVisibleInScrollArea(label);
    }
    if (focusTarget && effective == NoticeSeverity::Error) {
        focusTarget->setFocus(Qt::OtherFocusReason);
        ensureLabelVisibleInScrollArea(focusTarget);
    }
}

inline void clearNotice(QLabel *label) {
    setNotice(label, NoticeSeverity::None, {});
}

} // namespace lordly
