#pragma once
#include <QJsonObject>
#include <QJsonValue>

namespace lordly {
class Project;

bool trySimCommandOp(Project &project, const QJsonObject &request, QJsonValue &out);
} // namespace lordly
