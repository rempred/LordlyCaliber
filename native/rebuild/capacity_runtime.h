#pragma once
#include "engine/class_data.h"
#include "engine/capacity_placement.h"
#include "engine/rom_writer.h"
#include "rebuild/compiler.h"
#include <QByteArray>
#include <QMap>
#include <QSet>
#include <QString>
#include <QtTypes>
#include <optional>

namespace lordly {
// All arrays have independent allocations. Authored map sources end at59;
// slot60 is reserved for temporary wild encounters and never borrows a player.
struct CapacityRuntimeBuild {
    quint32 base = 0, codeAddress = 0, missionWorldTable = 0;
    quint32 movementRuleEntry = 0, movementWorkingTable = 0;
    quint32 actionTextKey = 0x01de67c2, itemTextKey = 0x01de0090, classTextKey = 0x01de45d4,
            consumableTextKey = 0x01de31ca;
    quint32 attackRecords = 0;
    int restHealing = 1;
    bool wideStatus = false;
    bool selectionAlignment = false;
    QByteArray alignmentTexture;
    QByteArray storage, code;
    QMap<QString, quint32> symbols, entries, custom;
    QMap<quint32, quint32> words, expected;
    QSet<quint32> pureReferenceSites;
    QMap<quint32, quint32> rewrittenOwners;
    QMap<quint32, quint32> entryGuards;
    QMap<quint32, QByteArray> ownerGuards;
    QByteArray trainingVariant;
    quint32 relocated(quint32 address, const ClassDataLayout &classes) const;
    QVector<ExportRange> pureReferenceRanges(const QByteArray &rom) const;
};
CapacityRuntimeBuild prepareCapacityRuntime(quint32 base, const Rom &rom);
void compileCapacityRuntime(CapacityRuntimeBuild &build, quint32 codeAddress,
                            const ClassDataLayout &classes, const Compiler &compiler,
                            const QString &directory);
// Applies only exact guarded instruction/data operands. Kept separate from
// export orchestration so tests can inspect every allocation and final target.
void applyCapacityRuntime(QByteArray &rom, const CapacityRuntimeBuild &build);
QByteArray installCapacityRuntime(const Rom &rom,const CapacityRuntimeBuild &build,
                                 const std::optional<CapacityPlacement> &prior = {});
} // namespace lordly
