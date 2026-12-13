#pragma once
#include <QJsonArray>
#include <QJsonObject>
#include <QStringList>

namespace lordly {
class Project;

QStringList agentCommandInputs(const QJsonObject &command);
QJsonArray runAgentCommands(Project &project, const QJsonArray &commands, const QString &library,
                            const QString &tools, bool &edited, bool independentReads = false,
                            const QStringList &protectedPaths = {}, bool allowProjectEdits = true);
QJsonObject agentCapabilities();
QString agentOnboarding();
QJsonObject agentCapabilityReport();
bool agentOperationIsReadOnly(const QString &operation);
} // namespace lordly
