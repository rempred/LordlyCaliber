#include "engine/item_data.h"
#include "engine/archive.h"
#include "engine/class_data.h"
#include "engine/resource.h"
#include "engine/text.h"
#include <algorithm>
#include <numeric>
namespace lordly {
static void validateItem(const ItemAsset &a) {
    if (a.record.size() != 32 || a.name.isEmpty() || a.name.size() > 128 ||
        a.name.contains(char(0)) || a.name.contains("\r\n"))
        throw Error("Item requires a 32-byte record and a nonempty encoded name");
}
ItemData ItemData::load(const Rom &rom) {
    rom.requireSupported();
    if (rom.revision())
        throw Error("Expandable items currently require US revision zero");
    const auto p = ClassPlacement::read(rom);
    const bool placed = p && p->layout.items;
    const quint32 base = placed ? p->layout.items : retailBase;
    const quint32 at = placed ? p->dataRomOffset + base - p->layout.indexBase : 0x62300;
    const int count = placed ? p->layout.itemCount : retailCount;
    const quint32 names = placed ? base + 12 + count * 32 : 0x8018b4b0;
    const quint32 end = placed ? p->layout.end : 0x8018c40c;
    ItemData result;
    result.prefix_ = rom.bytes().mid(at, 12);
    qsizetype namesEnd = 0;
    for (int id = 0; id < count; ++id) {
        ItemAsset a;
        a.record = rom.bytes().mid(at + 12 + id * 32, 32);
        const auto pointer = u32(a.record, 0);
        if ((pointer < names || pointer >= end) && !(id == 0 && !placed && pointer == 0x8019037c))
            throw Error("Item name lies outside its allocation");
        const auto start = placed ? qsizetype(at) + pointer - base : pointer - 0x8012a100U;
        const auto stop = rom.bytes().indexOf(char(0), start);
        if (stop < start || stop - start > 128 || (pointer < end && stop - start >= end - pointer))
            throw Error("Unterminated item name");
        a.name = rom.bytes().mid(start, stop - start);
        validateItem(a);
        result.entries_ << a;
        namesEnd = qMax(namesEnd, stop + 1);
    }
    const qsizetype metadata = placed ? (namesEnd + 15) & ~qsizetype(15) : 0;
    result.weaponTypes_ = WeaponTypes::load(rom, metadata,
        placed ? qsizetype(p->dataRomOffset) + p->layout.end - p->layout.indexBase : 0);
    if (!result.weaponTypes_.empty()) result.loadedTypesOffset_ = metadata;
    return result;
}
ItemData ItemData::fromRecords(const QVector<QByteArray> &records) {
    ItemData result;
    result.entries_.reserve(records.size());
    for (int id = 0; id < records.size(); ++id) {
        if (records[id].size() != 32)
            throw Error("Item record size mismatch");
        result.entries_.push_back({records[id], QByteArray("Item ") + QByteArray::number(id)});
    }
    return result;
}
void ItemData::set(int id, const ItemAsset &a) {
    if (id < 0 || id >= entries_.size())
        throw Error("Item ID is outside its table");
    validateItem(a);
    entries_[id] = a;
}
int ItemData::append(int source, const QByteArray &name) {
    if (source < 1 || source >= entries_.size() || entries_.size() >= maximumCount)
        throw Error("Choose an existing item; equipment IDs 1–510 are available");
    auto a = entries_[source];
    a.name = name;
    validateItem(a);
    entries_ << a;
    return int(entries_.size()) - 1;
}
QByteArray ItemData::recordsWithPrefix() const {
    auto bytes = prefix_;
    for (const auto &a : entries_)
        bytes += a.record;
    return bytes;
}
QByteArray ItemData::build(quint32 base) const {
    auto bytes = recordsWithPrefix();
    for (int id = 0; id < entries_.size(); ++id) {
        validateItem(entries_[id]);
        put32(bytes, 12 + id * 32, base + quint32(bytes.size()));
        bytes += entries_[id].name;
        bytes += char(0);
    }
    bytes += QByteArray((16 - bytes.size() % 16) % 16, 0);
    bytes += weaponTypes_.build(base + quint32(bytes.size()));
    if (base % 16 || quint64(base) + bytes.size() > 0x80800000ULL)
        throw Error("Expanded items exceed the permanent RDRAM allocation");
    return bytes;
}
qsizetype ItemData::weaponTypesOffset() const {
    qsizetype size = 12 + entries_.size() * 32;
    for (const auto &entry : entries_) size += entry.name.size() + 1;
    return (size + 15) & ~qsizetype(15);
}
QByteArray ItemData::buildSortNames(const Rom &rom, quint32 priorKey) const {
    const int count = int(entries_.size());
    QByteArray table(count * 8, 0);
    // Preserve retail 8-byte sort-name prefix bytes for unrenamed 0..277 when available.
    const qsizetype retailAt = qsizetype(resourceBase) + (priorKey ? priorKey : retailSortNamesKey);
    int copyCount = 0;
    if (retailAt + 8 <= rom.bytes().size()) {
        const quint32 stored = u32(rom.bytes(), retailAt);
        if (stored >= 4 && retailAt + 4 + qsizetype(stored) <= rom.bytes().size()) {
            const auto retailDecoded = Resource::load(rom, retailAt, qsizetype(stored) + 4).decoded;
            copyCount = std::min(count, int(retailDecoded.size() / 8));
            if (copyCount > 0)
                table.replace(0, copyCount * 8, retailDecoded.first(copyCount * 8));
        }
    }
    const auto retailData = ItemData::load(rom);
    for (int id = 1; id < count; ++id) {
        const bool renamed =
            id >= copyCount || id >= retailData.entries().size() ||
            entries_[id].name != retailData.entries()[id].name;
        if (renamed) {
            for (int k = 0; k < 7; ++k)
                table[id * 8 + k] = char(0);
            int dst = 0;
            for (int k = 0; k < entries_[id].name.size() && dst < 6; ++k) {
                const quint8 ch = quint8(entries_[id].name[k]);
                if (ch >= 0x20U)
                    table[id * 8 + dst++] = char(ch);
            }
        }
        table[id * 8 + 6] = char(0);
    }
    if (count > 0)
        table[6] = char(0);
    QVector<QString> keys(count);
    for (int id = 0; id < count; ++id)
        keys[id] = decodeText(entries_[id].name).simplified().toLower();
    QVector<int> order(count);
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        if (a == 0 || b == 0)
            return a < b;
        if (keys[a] != keys[b])
            return keys[a] < keys[b];
        return a < b;
    });
    for (int rank = 0; rank < count; ++rank)
        table[order[rank] * 8 + 7] = char(quint8(std::min(rank, 255)));

    const auto encoded = encodeLzss(table);
    if (decodeLzss(encoded, table.size()) != table)
        throw Error("Equipment sort-names compression failed readback");
    QByteArray container(8, 0);
    put32(container, 0, quint32(encoded.size() + 4));
    put32(container, 4, quint32(table.size()));
    container += encoded;
    while (container.size() % 16)
        container.append(char(-1));
    return container;
}
} // namespace lordly
