#pragma once
#include "engine/project.h"
#include <QDir>
#include <QJsonObject>
#include <QJsonValue>

namespace lordly {

QJsonObject agentFormatDataSlice(const QByteArray &bytes, const QJsonObject &o);
bool tryAgentRomToolboxOp(Project &p, const QJsonObject &o, const QDir &root, const QString &tools,
                          QJsonValue &out);

} // namespace lordly
