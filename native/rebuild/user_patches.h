#pragma once
#include "rebuild/compiler.h"
#include "rebuild/export_plan.h"
namespace lordly {
struct UserExtensionModuleInfo {
    QString id;
    QString language;
    quint32 address = 0;
    quint32 loadBytes = 0;
    quint32 bssBytes = 0;
    QMap<QString, quint32> entries;
    QMap<QString, quint32> symbols;
};
struct UserExtensionBuild {
    QByteArray payload;
    quint32 bssBytes = 0;
    quint32 moduleCount = 0;
    QMap<QString, quint32> exportedSymbols;
    QVector<UserExtensionModuleInfo> modules;
};
qint64 parsePatchInteger(const QJsonValue &value, qint64 fallback = 0);
struct ShiftableTarget {
    QString unit, scope, symbol;
};
bool isShiftablePatch(const QJsonObject &patch);
bool hasEnabledShiftablePatches(const QJsonArray &patches);
ShiftableTarget shiftableTarget(const QJsonObject &patch);
QVector<ShiftableOverride> shiftableOverrides(const QJsonArray &patches);
bool isExpansionPakPatch(const QJsonObject &patch);
bool isDataPatch(const QJsonObject &patch);
bool isRomTailPatch(const QJsonObject &patch);
bool hasEnabledExpansionPakPatches(const QJsonArray &patches);
ExportPlan::Ranges enabledUserPatchRanges(const QJsonArray &patches);
QByteArray parsePatchHexBytes(const QString &source);
QByteArray materializeDataPatchBytes(const QJsonObject &patch, const Rom &rom);
void validateUserPatches(const QJsonValue &value);
void putUserPatch(QJsonArray &patches, const QJsonObject &patch);
bool userPatchBytesMatch(const QJsonObject &span, const QByteArray &image,
                         const QByteArray &baseline = {});
qsizetype appendRomTailPatch(QByteArray &image, const QJsonObject &patch, const QByteArray &payload);
void validateModuleSource(const QString &source, const QMap<QString, QByteArray> &headers);
UserExtensionBuild buildUserExpansionPak(const QJsonArray &patches, const Compiler &compiler,
                                         const QString &directory);
// Compile a fixed-allocation or expansionPak candidate without installing it. Keep the complete
// output available even when fitting the declared allocation subsequently fails.
CompiledModule compileUserPatch(const QJsonObject &patch, const Compiler &compiler,
                                const QString &directory,
                                const QMap<QString, quint32> &extraBindings = {},
                                quint32 expansionAddress = 0x80500000U);
QByteArray fitUserPatch(const QJsonObject &patch, const CompiledModule &module);
QMap<QString, QByteArray> fitUserPatchDataParts(const QJsonObject &patch,
                                                const CompiledModule &module);
UserExtensionBuild addUserExpansionPak(ExportPlan &plan, const QJsonArray &patches,
                                       const Compiler &compiler, const QString &directory,
                                       QStringList &report);
void addUserPatches(ExportPlan &plan, const QJsonArray &patches, const Compiler &compiler,
                    const QString &directory, QStringList &report,
                    const UserExtensionBuild &extension, const QByteArray &baselineRom = {},
                    QVector<QPair<qsizetype, QByteArray>> *prePatchSnapshots = nullptr);
} // namespace lordly
