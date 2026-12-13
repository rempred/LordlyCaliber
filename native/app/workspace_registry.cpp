#include "app/workspace_registry.h"
#include "app/content_refresh.h"
#include <QScrollArea>
#include <QListWidget>
#include <QStackedWidget>
#include <QTabWidget>

namespace lordly {
void NavigationHistory::clear() {
    visits_.clear();
    cursor_ = -1;
}

void NavigationHistory::visit(const EditLocation &location) {
    if (location.editor.isEmpty())
        return;
    if (cursor_ >= 0) {
        const auto &last = visits_[cursor_];
        if (last.editor == location.editor && last.id == location.id &&
            last.child == location.child && last.key == location.key)
            return;
    }
    visits_.resize(cursor_ + 1);
    visits_.append(location);
    ++cursor_;
}

bool NavigationHistory::canMove(int delta) const {
    return cursor_ >= 0 && cursor_ + delta >= 0 && cursor_ + delta < visits_.size();
}

EditLocation NavigationHistory::destination(int delta) const {
    return canMove(delta) ? visits_[cursor_ + delta] : EditLocation{};
}

void NavigationHistory::advance(int delta) {
    if (canMove(delta))
        cursor_ += delta;
}

WorkspaceEntry &WorkspaceRegistry::add(WorkspaceEntry entry) {
    Q_ASSERT(!entry.id.isEmpty() && !find(entry.id));
    entries_.append(std::move(entry));
    return entries_.last();
}

const WorkspaceEntry *WorkspaceRegistry::find(const QString &id) const {
    for (const auto &entry : entries_)
        if (entry.id == id || entry.aliases.contains(id))
            return &entry;
    return nullptr;
}

const WorkspaceEntry *WorkspaceRegistry::active(QWidget *root) const {
    for (const auto &entry : entries_)
        if (entry.isAvailable() && entry.widget->isVisibleTo(root))
            return &entry;
    return nullptr;
}

QJsonObject WorkspaceRegistry::selectionState(QWidget *root) const {
    for (const auto &entry : entries_) {
        if (!entry.selectionState || !entry.isAvailable() || !entry.widget->isVisibleTo(root))
            continue;
        auto state = entry.selectionState();
        state["editor"] = entry.id;
        return state;
    }
    const auto entry = active(root);
    if (!entry || !entry->currentSelection)
        return {};
    const auto where = entry->currentSelection();
    return {{"editor", where.editor}, {"id", where.id}, {"child", where.child}, {"key", where.key}};
}

bool WorkspaceRegistry::findUses(QWidget *root, bool invoke) const {
    const auto entry = active(root);
    if (!entry || !entry->currentSelection || !entry->findUses)
        return false;
    const auto location = entry->currentSelection();
    if (location.editor.isEmpty())
        return false;
    if (invoke)
        entry->findUses(location);
    return true;
}

QListWidget *WorkspaceRegistry::catalog(const QString &id) const {
    const auto entry = find(id);
    return entry && entry->isAvailable() ? entry->catalog.data() : nullptr;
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
