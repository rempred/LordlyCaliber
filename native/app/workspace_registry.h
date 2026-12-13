#pragma once
#include "engine/change_report.h"
#include <QPointer>
#include <QWidget>
#include <functional>

namespace lordly {
struct WorkspaceEntry {
    QString id, title;
    QStringList aliases;
    QString group, breadcrumb;
    QPointer<QWidget> widget;
    std::function<bool()> available;
    std::function<bool(const EditLocation &)> open;
    std::function<EditLocation()> currentSelection;
    std::function<void(const EditLocation &)> findUses;
    QString actionName, searchTerms;

    bool isAvailable() const { return widget && (!available || available()); }
};

class WorkspaceRegistry {
  public:
    void clear() { entries_.clear(); }
    void add(WorkspaceEntry entry);
    const WorkspaceEntry *find(const QString &id) const;
    const QVector<WorkspaceEntry> &entries() const { return entries_; }
    bool open(const EditLocation &location) const;
    static void reveal(QWidget *widget);

  private:
    QVector<WorkspaceEntry> entries_;
};
} // namespace lordly
