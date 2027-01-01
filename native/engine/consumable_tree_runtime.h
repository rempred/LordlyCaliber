#pragma once
#include "engine/rom.h"
#include <QJsonObject>
#include <optional>
namespace lordly {
struct ConsumableTreePlacement {
    static constexpr int descriptorOffset=0x27c5400, descriptorSize=64;
    static constexpr int stateBytes = 2240;
    quint32 version = 3;
    quint32 romTailOffset = 0, romTailSize = 0, romTailCrc = 0, jsonOffsetInTail = 0, jsonLength = 0;
    quint32 offset=0,address=0,size=0;
    QByteArray data;
    QJsonObject model;
    quint32 directory=0,count=0;
    quint32 treeHasEntry=0;
    quint32 treeContextEntry=0;
    quint32 treeAllowedEntry=0;
    quint32 treeBeginEntry=0, treePrepareEntry=0;
    quint32 treeEffectEntry=0;
    quint32 treeDisplayKindEntry=0;
    quint32 fixedHealEntry=0;
    quint32 visualSelectEntry=0;
    quint32 effectParamsAddress=0;
    QMap<quint32, quint32> hookTargets; // legacy v1 retail ROM hook offset -> compiled RAM target
    static std::optional<ConsumableTreePlacement> read(const Rom &rom);
    QByteArray remove(const Rom &rom) const;
    QByteArray descriptor() const;
};
}
