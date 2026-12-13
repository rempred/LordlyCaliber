#pragma once
#include "rebuild/compiler.h"
namespace lordly {
QByteArray compileDisplaySite(const Compiler &, const QString &directory, const QString &name,
                              const QJsonObject &site, const QJsonObject &module,
                              const QByteArray &artwork, bool enabled);
void rebuildDisplayTools(const Project &, const Compiler &, const QString &directory,
                         BuildResult &);
}
