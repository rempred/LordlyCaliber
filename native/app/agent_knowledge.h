#pragma once
#include <QDir>
#include <QJsonObject>

namespace lordly {
// Package-only discovery. No ROM bytes or private research are consulted.
QJsonObject searchAgentKnowledge(const QDir &root, const QJsonObject &request);

namespace agent_knowledge {
QJsonObject json(const QDir &root, const QString &path);
} // namespace agent_knowledge
} // namespace lordly
