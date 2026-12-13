#pragma once
#include "engine/encounter_rate.h"
#include "rebuild/compiler.h"
#include <QByteArray>
#include <QMap>
#include <QString>

namespace lordly {
using EncounterEntries = QMap<QString, quint32>;
QByteArray compileDispatcher(const Compiler &, const EncounterRate &, quint32 scenarioRom,
                             const QString &directory, const QString &name, const EncounterEntries &entries = {});
QByteArray compileRewards(const Compiler &, quint32 rowsRom, const QString &directory,
                          const EncounterEntries &entries = {});
QByteArray compileBattleCaller(const Compiler &, const QJsonObject &owner, const QString &directory,
                               const EncounterEntries &entries);
}
