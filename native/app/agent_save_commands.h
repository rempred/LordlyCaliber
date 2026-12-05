#pragma once
#include <QJsonObject>
#include <QJsonValue>

namespace lordly {
class Project;

bool trySaveCommandOp(Project &project, const QJsonObject &request, QJsonValue &out);
QJsonObject agentSaveSchemas();
} // namespace lordly
