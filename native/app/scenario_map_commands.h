#pragma once
#include "engine/map_edits.h"
#include "engine/project.h"
#include <QJsonObject>
#include <QString>
#include <QUndoCommand>
#include <optional>
#include <utility>

namespace lordly {

class MapWorldCommand final : public QUndoCommand {
  public:
    MapWorldCommand(Project *p, QJsonObject before, QJsonObject after,
                    const QString &label = "Move treasure on map")
        : QUndoCommand(label), project_(p), before_(std::move(before)), after_(std::move(after)) {}
    void undo() override {
        project_->setWorld(before_);
    }
    void redo() override {
        project_->setWorld(after_);
    }

  private:
    Project *project_;
    QJsonObject before_, after_;
};

class FieldEditCommand final : public QUndoCommand {
  public:
    FieldEditCommand(Project *p, FieldEditDelta delta, const QString &label)
        : QUndoCommand(label), project_(p), delta_(std::move(delta)) {}
    void undo() override {
        project_->applyMapDelta(delta_, false);
    }
    void redo() override {
        project_->applyMapDelta(delta_, true);
    }

  private:
    Project *project_;
    FieldEditDelta delta_;
};

class SiteTopologyCommand final : public QUndoCommand {
  public:
    SiteTopologyCommand(Project *p, QJsonObject beforeWorld, QJsonObject afterWorld,
                        FieldEditDelta mapDelta, const QString &label)
        : QUndoCommand(label), project_(p), beforeWorld_(std::move(beforeWorld)),
          afterWorld_(std::move(afterWorld)), mapDelta_(std::move(mapDelta)) {}
    void undo() override {
        project_->setWorld(beforeWorld_);
        project_->applyMapDelta(mapDelta_, false);
    }
    void redo() override {
        project_->setWorld(afterWorld_);
        project_->applyMapDelta(mapDelta_, true);
    }

  private:
    Project *project_;
    QJsonObject beforeWorld_, afterWorld_;
    FieldEditDelta mapDelta_;
};

class PortalMapCommand final : public QUndoCommand {
  public:
    PortalMapCommand(Project *p, QJsonObject beforePortals, QJsonObject afterPortals,
                     std::optional<FieldEditDelta> mapDelta, const QString &label)
        : QUndoCommand(label), project_(p), beforePortals_(std::move(beforePortals)),
          afterPortals_(std::move(afterPortals)), mapDelta_(std::move(mapDelta)) {}
    void undo() override {
        project_->setPortalSpawner(beforePortals_);
        if (mapDelta_ && !mapDelta_->empty())
            project_->applyMapDelta(*mapDelta_, false);
    }
    void redo() override {
        project_->setPortalSpawner(afterPortals_);
        if (mapDelta_ && !mapDelta_->empty())
            project_->applyMapDelta(*mapDelta_, true);
    }

  private:
    Project *project_;
    QJsonObject beforePortals_, afterPortals_;
    std::optional<FieldEditDelta> mapDelta_;
};

} // namespace lordly
