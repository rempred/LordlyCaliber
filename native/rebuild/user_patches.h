#pragma once
#include "rebuild/compiler.h"
#include "rebuild/export_plan.h"
namespace lordly {
void validateUserPatches(const QJsonValue &value);
void validateModuleSource(const QString &source, const QMap<QString, QByteArray> &headers);
// Compile a fixed-allocation candidate without installing it. Keep the complete
// output available even when fitting the declared allocation subsequently fails.
CompiledModule compileUserPatch(const QJsonObject &patch, const Compiler &compiler,
                                const QString &directory);
QByteArray fitUserPatch(const QJsonObject &patch, const CompiledModule &module);
void addUserPatches(ExportPlan &plan, const QJsonArray &patches, const Compiler &compiler,
                    const QString &directory, QStringList &report);
} // namespace lordly
