#pragma once
#include "app/main_window.h"
#include "engine/project.h"
#include <QLabel>
#include <QObject>
#include <QString>

namespace lordly {

inline bool bugfixOn(const Project *project, const QString &id) {
    return project && project->tools() && project->tools()->bugfixes().isEnabled(id);
}

inline bool bugfixAvailable(const Project *project) {
    return project && project->tools() && project->tools()->bugfixes().available();
}

inline QString bugfixLink(const QString &id,
                          const QString &label = QStringLiteral("Rules and Balance -> Bug Fixes")) {
    return QString("<a href=\"bugfix:%1\">%2</a>").arg(id.toHtmlEscaped(), label.toHtmlEscaped());
}

inline QString toolLink(const QString &key,
                        const QString &label = QStringLiteral("Rules and Balance -> Display and options")) {
    return QString("<a href=\"tool:%1\">%2</a>").arg(key.toHtmlEscaped(), label.toHtmlEscaped());
}

inline QString appRouteLink(const QString &href, const QString &label) {
    return QString("<a href=\"%1\">%2</a>").arg(href.toHtmlEscaped(), label.toHtmlEscaped());
}

inline void installBugfixLinkHandler(QLabel *label) {
    if (!label)
        return;
    label->setTextFormat(Qt::RichText);
    label->setTextInteractionFlags(Qt::TextBrowserInteraction);
    label->setOpenExternalLinks(false);
    if (label->property("_lcBugfixLinksInstalled").toBool())
        return;
    label->setProperty("_lcBugfixLinksInstalled", true);
    QObject::connect(label, &QLabel::linkActivated, label, [label](const QString &link) {
        auto *mw = qobject_cast<MainWindow *>(label->window());
        if (!mw)
            return;
        if (link.startsWith("bugfix:")) {
            mw->navigateTo({"bugfix", -1, -1, link.mid(7)});
        } else if (link.startsWith("tool:")) {
            mw->navigateTo({"tools", -1, -1, link.mid(5)});
        } else if (link.startsWith("rule:")) {
            mw->navigateTo({"rule", -1, -1, link.mid(5)});
        } else if (link.startsWith("promotion:")) {
            mw->navigateTo({"classes", link.mid(10).toInt(), -1, "promotionEditor"});
        } else if (link.startsWith("eventRow:")) {
            mw->navigateTo({"story-event", link.mid(9).toInt(), -1, {}});
        }
    });
}

inline void setBugfixNote(QLabel *label, bool active, const QString &activeHtml,
                          const QString &vanillaHtml, bool warning = false) {
    if (!label)
        return;
    installBugfixLinkHandler(label);
    if (warning)
        label->setStyleSheet("QLabel { color: #b45309; font-weight: 600; }");
    else if (active)
        label->setStyleSheet("QLabel { color: #2f6b2f; }");
    else
        label->setStyleSheet("QLabel { color: #54370e; }");
    label->setText(active ? activeHtml : vanillaHtml);
}

} // namespace lordly
