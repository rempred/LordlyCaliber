#pragma once
#include <QDir>
#include <QImage>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QStringList>
#include <optional>

namespace lordly {
class Project;

std::optional<qint64> agentParseInt(const QJsonValue &value);
std::optional<quint32> agentBindingAddress(const QJsonValue &value);
qint64 agentInt(const QJsonValue &value, const QString &key);
quint32 agentUInt32(const QJsonValue &value, const QString &key);
int agentBoundedInt(const QJsonValue &value, const QString &key, int low, int high);
QString agentReqStr(const QJsonObject &object, const QString &key);
bool agentOptBool(const QJsonObject &object, const QString &key, bool fallback = false);
void agentRequireRev0(const Project &project, const QString &operation);
QJsonObject agentBinaryJson(const QByteArray &bytes);
QJsonObject agentPngJson(const QImage &image);
QString agentToolchainDirectory(const QString &requested);
QByteArray agentFileBytes(const QString &path);
QString agentPackageFile(const QDir &root, const QString &name);
QString agentPathKey(const QString &path);
void checkAgentDestination(const QString &path, const QStringList &inputs);

class AgentStagedWrites {
  public:
    explicit AgentStagedWrites(QStringList inputs);
    QByteArray read(const QString &path) const;
    QString stage(const QString &path, const QByteArray &bytes);
    QJsonObject png(const QImage &image, const QString &path);
    QImage loadPng(const QJsonObject &request) const;
    void commit();

  private:
    QStringList inputs_;
    QMap<QString, QPair<QString, QByteArray>> pending_;
};

struct AgentExecutionContext {
    Project &project;
    QDir library;
    QString tools;
    bool &edited;
    AgentStagedWrites files;
};

struct AgentOwnedSpan {
    qint64 start, end;
    QString kind, group, name;
};
const QVector<AgentOwnedSpan> &agentOwnedSpans();
QJsonArray agentProtectedConflicts(qint64 offset, qint64 capacity);
} // namespace lordly
