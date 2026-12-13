#pragma once
#include <QJsonObject>
#include <QMap>
namespace lordly {
enum class WorkspaceOp {
    Windows, UseWindow, Pages, OpenPage, Controls, Inspect, Items, Cell, Select, Expand, Edit,
    Activate, Set, Navigate, Save, Export, Image, MenuItems, Focus, Key, Pointer, Wheel, Drop,
    Transfer, Clipboard, File, Reject
};
struct WorkspaceOperation {
    WorkspaceOp op;
    QJsonObject schema;
};
const QMap<QString, WorkspaceOperation> &workspaceOperations();

QJsonObject agentSchema(const QString &operation = {});
}
