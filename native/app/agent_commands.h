#pragma once
#include "engine/project.h"
namespace lordly {
QString agentPathKey(const QString &path);
QStringList agentCommandInputs(const QJsonObject &command);
void checkAgentDestination(const QString &path, const QStringList &inputs);

class AgentCommandFiles {
  public:
    explicit AgentCommandFiles(QStringList inputs) : inputs_(std::move(inputs)) {}
    QByteArray read(const QString &path) const;
    QString stage(const QString &path, const QByteArray &bytes);
    QJsonObject png(const QImage &image, const QString &path);
    QImage loadPng(const QJsonObject &request) const;
    void commit();

  private:
    QStringList inputs_;
    QMap<QString, QPair<QString, QByteArray>> pending_;
};

QJsonArray runAgentCommands(Project &project, const QJsonArray &commands, const QString &library,
                            const QString &tools, bool &edited, bool independentReads = false,
                            const QStringList &protectedPaths = {}, bool allowProjectEdits = true);
QJsonObject agentCapabilities();
QString agentOnboarding();
QJsonObject agentCapabilityReport();
bool agentOperationIsReadOnly(const QString &operation);
QJsonObject agentSchema(const QString &operation = {});
} // namespace lordly
