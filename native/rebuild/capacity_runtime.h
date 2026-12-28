#pragma once
#include "engine/class_data.h"
#include "engine/capacity_placement.h"
#include "rebuild/compiler.h"
#include <QByteArray>
#include <QMap>
#include <QString>
#include <QVector>
#include <QtTypes>
#include <optional>

namespace lordly {
struct CapacityArraySpec {
    const char *group;
    const char *symbol;
    quint32 oldVram;
    quint32 oldSize;
    quint32 offset;
    const char *coexistScope; // Empty for permanent BSS; "ovl_07" for ovl_07 BSS.
};
const QVector<CapacityArraySpec> &capacityArraySpecs();

// All arrays have independent allocations. Authored map sources end at 59;
// slot 60 is reserved for temporary wild encounters and never borrows a player.
// Wave A compiles only the permanent core helpers into LC05CLAS; all overlay
// owners, loop bounds, and pool references compile natively in ShiftableLinker.
struct CapacityRuntimeBuild {
    quint32 base = 0, codeAddress = 0;
    quint32 attackRecords = 0;
    QByteArray storage, code;
    QMap<QString, quint32> symbols, entries, custom;
    QMap<quint32, quint32> words, expected;
    quint32 relocated(quint32 address, const ClassDataLayout &classes) const;
};
CapacityRuntimeBuild prepareCapacityRuntime(quint32 base, const Rom &rom);
void compileCapacityRuntime(CapacityRuntimeBuild &build, quint32 codeAddress,
                            const ClassDataLayout &classes, const Compiler &compiler,
                            const QString &directory);
// Applies only the three early-boot quick-save table words.
void applyCapacityRuntime(QByteArray &rom, const CapacityRuntimeBuild &build);
QByteArray installCapacityRuntime(const Rom &rom, const CapacityRuntimeBuild &build,
                                 const std::optional<CapacityPlacement> &prior = {});
} // namespace lordly
