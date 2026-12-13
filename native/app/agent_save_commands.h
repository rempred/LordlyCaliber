#pragma once
#include <QJsonObject>
#include <QJsonValue>

namespace lordly {
class AgentStagedWrites;
class Project;

bool trySaveCommandOp(Project &project, const QJsonObject &request, QJsonValue &out,
                      AgentStagedWrites &files);
} // namespace lordly
