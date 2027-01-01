#pragma once
#include "engine/consumable_effects.h"
#include "engine/consumable_tree_runtime.h"
#include "rebuild/compiler.h"
namespace lordly {
struct ConsumableTreeInput {
    ConsumableEffects effects;
    quint32 romTailOffset = 0, jsonOffsetInTail = 0, jsonLength = 0, romTailSize = 0, romTailCrc = 0;
    QMap<int, quint32> visualOffsets;
    QByteArray buildRomTail(const Rom &source);
};
ConsumableTreePlacement buildConsumableTrees(const ConsumableTreeInput &, quint32 address,
    quint32 offset, const Compiler &, const QString &, const std::function<quint32(quint32)> &relocate,
    quint32 customFlagsRam = 0, int consumableCount = 45, int bagCapacity = 40,
    quint32 nativeServicesRam = 0, int equipmentInventoryCapacity = 278);
QByteArray installConsumableTrees(const QByteArray &image,const ConsumableTreePlacement &);
}
