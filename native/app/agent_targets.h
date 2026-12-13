#pragma once
#include <QJsonArray>
#include <QJsonObject>
#include <QStringList>

namespace lordly::agent_targets {
QJsonArray sources(const QJsonObject &catalog, const QJsonArray &imports = {});
QString resolve(const QJsonObject &source, const QString &query);
QStringList aliases(const QJsonObject &source, const QString &target = {});
QString searchText(const QJsonObject &source);
} // namespace lordly::agent_targets
