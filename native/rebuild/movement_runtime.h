#pragma once
#include "engine/movement_runtime.h"
#include "engine/movement_types.h"
#include "rebuild/compiler.h"
namespace lordly {
struct MovementInput {
    MovementTypes types;
    Rom source;
    bool capacity = false;
    QMap<QString, quint32> bindings;
    int classCount = 0;
};
struct MovementDataRuntime {
    quint32 address = 0;
    quint32 offset = 0;
    quint32 size = 0;
    QByteArray data;
    quint32 initialAddr = 0;
    quint32 workingAddr = 0;
    quint32 speedsAddr = 0;
    quint32 kindsAddr = 0;
    quint32 priorityAddr = 0;
    quint32 rulesAddr = 0;
    quint32 curveAddr = 0;
    int rows = 0;
    int count = 0;
    quint32 kindEntry = 0;
    quint32 ruleEntry = 0;
    quint32 factorEntry = 0;
    quint32 profileSelectorEntry = 0;
    quint32 refreshSavedEntry = 0;
    quint32 rawEntry = 0;
    quint32 setupEntry = 0;
};
MovementDataRuntime buildMovementDataRuntime(const MovementInput &, quint32 address, quint32 offset,
                                             const Compiler &, const QString &,
                                             const std::function<quint32(quint32)> &relocate);
MovementPlacement buildMovementRuntime(const MovementInput &, quint32 address, quint32 offset,
                                       const Compiler &, const QString &,
                                       const std::function<quint32(quint32)> &relocate);
void installMovementRuntime(QByteArray &, const MovementPlacement &);
} // namespace lordly
