#pragma once
#include <QFlags>
#include <QUndoCommand>
#include <QUndoStack>
#include <functional>

class QWidget;

namespace lordly {
struct ProjectChangeSet {
    enum Domain {
        Classes = 1 << 0, Attacks = 1 << 1, Items = 1 << 2, Consumables = 1 << 3,
        Shops = 1 << 4, Scenarios = 1 << 5, Events = 1 << 6, Scenes = 1 << 7,
        Dialogue = 1 << 8, Artwork = 1 << 9, WorldMap = 1 << 10, GameRules = 1 << 11,
        Names = 1 << 12, Saves = 1 << 13, Encounters = 1 << 14, All = (1 << 15) - 1
    };
    Q_DECLARE_FLAGS(Domains, Domain)
    Domains domains;
    static ProjectChangeSet allContent() { return {All}; }
};
Q_DECLARE_OPERATORS_FOR_FLAGS(ProjectChangeSet::Domains)
using Domain = ProjectChangeSet::Domain;

class DomainUndoCommand : public QUndoCommand {
  public:
    DomainUndoCommand(const QString &label, ProjectChangeSet::Domains domains)
        : QUndoCommand(label), changes_{domains} {}
    ProjectChangeSet changes() const { return changes_; }

  protected:
    ProjectChangeSet changes_;
};
class GameRuleUndoCommand : public DomainUndoCommand {
  public:
    explicit GameRuleUndoCommand(const QString &label)
        : DomainUndoCommand(label, Domain::GameRules) {}
};
class WorldMapUndoCommand : public DomainUndoCommand {
  public:
    explicit WorldMapUndoCommand(const QString &label)
        : DomainUndoCommand(label, Domain::WorldMap) {}
};

void watchProjectChanges(QUndoStack *undo, QWidget *owner, ProjectChangeSet::Domains interested,
                         std::function<void(const ProjectChangeSet &)> refresh);
void flushPendingProjectRefresh(QWidget *owner);
void watchContentChanges(QUndoStack *undo, QObject *receiver, std::function<void()> refresh,
                         bool includeWorldMap = false);
} // namespace lordly
