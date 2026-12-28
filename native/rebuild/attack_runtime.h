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
                                bool zeroSmcHighAttack = false, bool waveA = true);
// Restore only authenticated attack-owned words before other feature exporters.
QByteArray removeAttackReferences(const Rom &);
QByteArray installAttackReferences(const Rom &, const AttackPlacement &);
} // namespace lordly
