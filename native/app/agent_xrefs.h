#pragma once
#include "app/agent_symbol_index.h"

namespace lordly {
QJsonObject lookupAgentSymbol(const QDir &root, const QByteArray &romBytes, const QString &name,
                              const QString &placement = {});
QJsonObject lookupAgentSymbolRequest(const QDir &root, const QByteArray &romBytes,
                                     const QJsonObject &request);
QJsonObject queryAgentXrefs(const QDir &root, const QByteArray &romBytes,
                            const QJsonObject &request);
} // namespace lordly
