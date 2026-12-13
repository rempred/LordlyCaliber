#pragma once
#include <QJsonObject>
#include <QJsonValue>

namespace lordly {
class AgentCommandFiles;
class Project;

bool trySaveCommandOp(Project &project, const QJsonObject &request, QJsonValue &out,
                         AgentCommandFiles &files);
QJsonObject agentSaveSchemas();
} // namespace lordly
