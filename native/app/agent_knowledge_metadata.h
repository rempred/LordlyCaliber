#pragma once
#include "app/agent_knowledge.h"
#include "app/agent_ownership.h"

namespace lordly {
struct IndexedAlias {
    QString name;
    QString path;
    QString jsonPointer;
    quint32 ramAddress = 0;
};

namespace agent_knowledge {
QByteArray read(const QDir &root, const QString &path);
QStringList packageFiles(const QDir &root, const QString &folder);
void collectAliases(const QJsonValue &value, const QString &path, const QString &pointer,
                    QVector<IndexedAlias> &result);
void aliases(const QJsonValue &value, const QString &path, const QString &pointer,
             QJsonArray &result);
QJsonArray moduleAliases(const QDir &root, const QStringList &files);
QJsonObject evidence(const QString &path, const QString &status, int line = 0,
                     const QString &pointer = {});
QJsonObject ownerRow(const QJsonObject &owner, int index);
QJsonObject memberRow(const QJsonObject &owner, int index, const QString &name);
QJsonArray ownersAt(const AgentOwnership &ownership, qint64 address);
QJsonArray placements(const QJsonObject &index, qint64 offset, qint64 size);
QJsonObject regionRow(const QJsonObject &region, const QJsonObject &index);
QJsonArray notes();
} // namespace agent_knowledge
} // namespace lordly
