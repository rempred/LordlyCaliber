#pragma once
#include "engine/project.h"
namespace lordly {
QJsonArray runAgentCommands(Project &project, const QJsonArray &commands, const QString &library,
                            const QString &tools, bool &edited, bool independentReads = false);
QJsonObject agentCapabilities();
QString agentOnboarding();
QJsonObject agentCapabilityReport();
bool agentOperationIsReadOnly(const QString &operation);
QJsonObject agentSchema(const QString &operation = {});
} // namespace lordly
