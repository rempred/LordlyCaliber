#pragma once
#include "engine/project.h"
#include <QJsonArray>
#include <functional>
class QTreeWidget;
namespace lordly {
class ConsumableTreeModel;
constexpr int ConsumableNodeRole = Qt::UserRole + 1;
constexpr int ConsumableBranchRole = Qt::UserRole + 2;
using MoveConsumableEffect = std::function<bool(int, int)>;
QTreeWidget *createConsumableTreeView(const ConsumableTreeModel &tree, MoveConsumableEffect moved);
constexpr int ConsumableIdentityRole = Qt::UserRole + 3;
QString consumableStepLabel(const Project &project, const QJsonObject &node);
} // namespace lordly
