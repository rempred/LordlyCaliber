#pragma once
#include "rebuild/compiler.h"
#include "rebuild/shiftable_linker.h"
#include <QMap>
namespace lordly {
QByteArray compileDisplaySite(const Compiler &, const QString &directory, const QString &name,
                              const QJsonObject &site, const QJsonObject &module,
                              const QByteArray &artwork, bool enabled,
                              const QMap<QString, quint32> &symbolOverrides = {});
void rebuildDisplayTools(const Project &, const Compiler &, const QString &directory,
                         BuildResult &, bool skipLuck = false, bool skipAlignment = false);
void rebuildDisplayToolPayloadPostShift(const Project &, ToolLabel kind, const LinkedLayout &layout,
                                        const Compiler &, const QString &directory, BuildResult &);
}
