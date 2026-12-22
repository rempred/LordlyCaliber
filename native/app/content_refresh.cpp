#include "app/content_refresh.h"
#include <QEvent>
#include <QWidget>
#include <QPointer>
#include <algorithm>
#include <utility>

namespace lordly {
namespace {
ProjectChangeSet changesFor(const QUndoCommand *command) {
    if (auto typed = dynamic_cast<const DomainUndoCommand *>(command))
        return typed->changes();
    if (!command || !command->childCount())
        return ProjectChangeSet::allContent();
    ProjectChangeSet result;
    for (int i = 0; i < command->childCount(); ++i)
        result.domains |= changesFor(command->child(i)).domains;
    return result;
}

void observe(QUndoStack *undo, QObject *receiver, ProjectChangeSet::Domains interested,
             std::function<void(const ProjectChangeSet &)> refresh) {
    if (!undo)
        return;
    QObject::connect(undo, &QUndoStack::indexChanged, receiver,
        [undo, interested, refresh = std::move(refresh), previous = undo->index()](int index) mutable {
            // Merging or pushing at the undo limit can leave the index unchanged.
            const int first = index == previous ? index - 1 : std::min(previous, index);
            const int end = std::max(previous, index);
            previous = index;
            ProjectChangeSet changes;
            if (first < 0 || end > undo->count())
                changes = ProjectChangeSet::allContent();
            else
                for (int i = first; i < end; ++i)
                    changes.domains |= changesFor(undo->command(i)).domains;
            if (changes.domains & interested)
                refresh(changes);
        });
}

class ProjectRefresh final : public QObject {
  public:
    ProjectRefresh(QWidget *owner, std::function<void(const ProjectChangeSet &)> refresh)
        : QObject(owner), refresh_(std::move(refresh)) {
        owner->installEventFilter(this);
    }
    void add(const ProjectChangeSet &changes) {
        pending_.domains |= changes.domains;
        if (static_cast<QWidget *>(parent())->isVisible())
            flush();
    }
    void flush() {
        if (pending_.domains)
            refresh_(std::exchange(pending_, {}));
    }

  private:
    bool eventFilter(QObject *, QEvent *event) override {
        if (event->type() == QEvent::Show)
            flush();
        return false;
    }
    ProjectChangeSet pending_;
    std::function<void(const ProjectChangeSet &)> refresh_;
};
} // namespace

void watchProjectChanges(QUndoStack *undo, QWidget *owner, ProjectChangeSet::Domains interested,
                         std::function<void(const ProjectChangeSet &)> refresh) {
    auto watcher = new ProjectRefresh(owner, std::move(refresh));
    observe(undo, watcher, interested, [watcher](const ProjectChangeSet &set) { watcher->add(set); });
}

void flushPendingProjectRefresh(QWidget *owner) {
    if (!owner)
        return;
    // A refresh can rebuild the owner's child widgets.
    QVector<QPointer<ProjectRefresh>> watchers;
    for (auto child : owner->children())
        if (auto watcher = dynamic_cast<ProjectRefresh *>(child))
            watchers.append(watcher);
    for (const auto &watcher : watchers)
        if (watcher)
            watcher->flush();
}

void watchContentChanges(QUndoStack *undo, QObject *receiver, std::function<void()> refresh,
                         bool includeWorldMap) {
    ProjectChangeSet::Domains interested = Domain::All;
    interested.setFlag(Domain::GameRules, false);
    interested.setFlag(Domain::Encounters, false);
    interested.setFlag(Domain::WorldMap, includeWorldMap);
    observe(undo, receiver, interested, [refresh = std::move(refresh)](const auto &) { refresh(); });
}
} // namespace lordly
