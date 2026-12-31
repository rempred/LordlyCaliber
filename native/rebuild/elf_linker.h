#pragma once
#include <QByteArray>
#include <QJsonObject>
#include <QMap>
#include <QString>
#include <QtTypes>

namespace lordly {
struct CompiledModule;

QByteArray readBuildFile(const QString &path);
void writeTempFile(const QString &path, const QByteArray &bytes);
int elfSectionHeader(const QByteArray &elf, const QByteArray &name);
QByteArray elfSectionBytes(const QByteArray &elf, const QByteArray &name);
void projectTuObject(QByteArray &object, const QJsonObject &plan);
QByteArray extractTuPart(const QByteArray &linked, const QJsonObject &plan,
                         const QJsonObject &part, const QString &symbol);
CompiledModule readLinkedModule(const QString &directory, const QString &name, quint32 address,
                                const QByteArray &bytes, const QMap<QString, quint32> &symbols,
                                bool inlineReadOnlyData, bool verifiedTables = false);
void readExpansionSymbols(CompiledModule &result, const QByteArray &elf, const QString &name,
                          bool assemblyInput);
} // namespace lordly
