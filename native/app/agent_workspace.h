#pragma once
#include <QJsonObject>
#include <QMap>
#include <QStringList>

class QApplication;

namespace lordly {
class Project;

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

int runAgentWorkspace(QApplication &application, Project project, const QString &input,
                      const QString &tools = {}, QStringList inputs = {});
} // namespace lordly
