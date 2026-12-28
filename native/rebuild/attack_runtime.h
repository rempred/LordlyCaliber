#pragma once
#include "engine/attack_data.h"
#include "rebuild/compiler.h"
namespace lordly {
QMap<QString, quint32> attackSymbols(const QJsonObject &catalog,
    const std::function<quint32(quint32)> &relocate = {});
QMap<QString, QByteArray> attackHeaders(bool zeroSmcHighAttack = false);
QByteArray attackSource(const QString &name);
QByteArray compileAttackRuntime(const AttackData &, AttackPlacement &, const Compiler &,
                                const QString &directory,
                                const std::function<quint32(quint32)> &relocateNative = {},
                                bool zeroSmcHighAttack = false);
// Restore only authenticated legacy non-Wave-A attack-owned words before upgrade.
QByteArray removeAttackReferences(const Rom &);
} // namespace lordly
