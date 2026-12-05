#pragma once
#include "engine/project.h"
#include <QJsonArray>
#include <functional>
class QTreeWidget;
class QTreeWidgetItem;
namespace lordly {
constexpr int ConsumableNodeRole = Qt::UserRole + 1;
constexpr int ConsumableBranchRole = Qt::UserRole + 2;
using MoveConsumableEffect = std::function<bool(QTreeWidgetItem *, QTreeWidgetItem *)>;
QTreeWidget *createConsumableTreeView(MoveConsumableEffect moved);
void moveConsumableRow(QTreeWidgetItem *effect, QTreeWidgetItem *branch);
QJsonArray consumableSteps(const QTreeWidgetItem *branch);
QString consumableStepLabel(const Project &project, const QJsonObject &node);
} // namespace lordly
