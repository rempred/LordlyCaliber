#include "app/workspace_registry.h"
#include "app/content_refresh.h"
#include <QScrollArea>
#include <QStackedWidget>
#include <QTabWidget>

namespace lordly {
void WorkspaceRegistry::add(WorkspaceEntry entry) {
    Q_ASSERT(!entry.id.isEmpty() && !find(entry.id));
    entries_.append(std::move(entry));
}

const WorkspaceEntry *WorkspaceRegistry::find(const QString &id) const {
    for (const auto &entry : entries_)
        if (entry.id == id || entry.aliases.contains(id))
            return &entry;
    return nullptr;
}

bool WorkspaceRegistry::open(const EditLocation &location) const {
    const auto *entry = find(location.editor);
    if (!entry || !entry->isAvailable())
        return false;
    reveal(entry->widget);
    if (!entry->open)
        return true;
    auto target = location;
    target.editor = entry->id;
    return entry->open(target);
}

void WorkspaceRegistry::reveal(QWidget *widget) {
    if (!widget)
        return;
    QVector<QPointer<QWidget>> chain;
    for (auto page = widget; page; page = page->parentWidget())
        chain.prepend(page);
    // Select inner pages first so showing the workspace never refreshes a stale sibling.
    for (int i = int(chain.size()) - 1; i > 0; --i) {
        auto stack = qobject_cast<QStackedWidget *>(chain[i - 1].data());
        if (!stack || !chain[i] || stack->indexOf(chain[i]) < 0)
            continue;
        auto tabs = qobject_cast<QTabWidget *>(stack->parentWidget());
        if (tabs && tabs->indexOf(chain[i]) >= 0)
            tabs->setCurrentWidget(chain[i]);
        else
            stack->setCurrentWidget(chain[i]);
    }
    for (auto &page : chain)
        flushPendingProjectRefresh(page);
    if (auto target = chain.last().data()) {
        target->setFocus(Qt::OtherFocusReason);
        for (auto parent = target->parentWidget(); parent; parent = parent->parentWidget())
            if (auto scroll = qobject_cast<QScrollArea *>(parent))
                scroll->ensureWidgetVisible(target);
    }
}
} // namespace lordly
