#pragma once
#include "engine/rom.h"
#include <QByteArray>
#include <QVector>

namespace lordly {
struct ConsumableAsset {
    QByteArray record; // 12 bytes: u32 namePtr, u32 price/flags, u8 targetMode, u8 flags9, u8 pad10, u8 pad11
    QByteArray name;
};

// Consumable IDs use 8 bits (1..254; 0 is None, 255 is empty sentinel in menus/packs).
class ConsumableData {
  public:
    static constexpr int recordSize = 12;
    static constexpr int retailCount = 45, maximumCount = 255;
    static constexpr quint32 retailBase = 0x8018e6ccU;
    static constexpr quint32 retailRomOffset = 0x645ccU;
    static constexpr quint32 retailNamesBegin = 0x80190380U;
    static constexpr quint32 retailNamesEnd = 0x801906c4U;
    static constexpr quint32 retailSortNamesKey = 0x01dc80aeU;
    static constexpr quint32 resourceBase = 0x594280U;
    static constexpr int retailBagCapacity = 40;
    static constexpr int maximumBagCapacity = 254;

    static ConsumableData load(const Rom &rom);
    static ConsumableData fromRecords(const QVector<QByteArray> &records);

    const QVector<ConsumableAsset> &entries() const { return entries_; }
    int append(int source, const QByteArray &name);
    void set(int id, const ConsumableAsset &asset);
    QByteArray build(quint32 base) const;
    QByteArray buildSortNames(const Rom &rom) const;

  private:
    QVector<ConsumableAsset> entries_;
};
} // namespace lordly
