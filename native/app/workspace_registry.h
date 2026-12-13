#pragma once
#include "engine/change_report.h"
#include <QJsonObject>
#include <QPointer>
#include <QWidget>
#include <functional>

class QListWidget;
namespace lordly {
class NavigationHistory {
  public:
    void clear();
    void visit(const EditLocation &location);
    bool canMove(int delta) const;
    EditLocation destination(int delta) const;
    void advance(int delta);

  private:
    QVector<EditLocation> visits_;
    int cursor_ = -1;
};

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
    QPointer<QListWidget> catalog;
    std::function<QJsonObject()> selectionState;

    bool isAvailable() const { return widget && (!available || available()); }
};

class WorkspaceRegistry {
  public:
    void clear() { entries_.clear(); }
    WorkspaceEntry &add(WorkspaceEntry entry);
    const WorkspaceEntry *active(QWidget *root) const;
    bool findUses(QWidget *root, bool invoke) const;
    QJsonObject selectionState(QWidget *root) const;
    QListWidget *catalog(const QString &id) const;
    const WorkspaceEntry *find(const QString &id) const;
    const QVector<WorkspaceEntry> &entries() const { return entries_; }
    bool open(const EditLocation &location) const;
    static void reveal(QWidget *widget);

  private:
    QVector<WorkspaceEntry> entries_;
};
} // namespace lordly
