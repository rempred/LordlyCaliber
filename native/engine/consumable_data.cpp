#include "engine/consumable_data.h"
#include "engine/class_data.h"
#include "engine/resource.h"
#include "engine/text.h"
#include <algorithm>
#include <numeric>

namespace lordly {
namespace {
void validateConsumable(const ConsumableAsset &a) {
    if (a.record.size() != ConsumableData::recordSize || a.name.isEmpty() || a.name.size() > 128 ||
        a.name.contains(char(0)) || a.name.contains("\r\n"))
        throw Error("Consumable requires a 12-byte record and a nonempty encoded name");
}
} // namespace

ConsumableData ConsumableData::load(const Rom &rom) {
    rom.requireSupported();
    if (rom.revision())
        throw Error("Expandable consumables currently require US revision zero");
    const auto p = ClassPlacement::read(rom);
    const bool placed = p && p->layout.consumables != 0;
    const quint32 base = placed ? p->layout.consumables : retailBase;
    const quint32 at = placed ? p->dataRomOffset + base - p->layout.indexBase : retailRomOffset;
    const int count = placed ? p->layout.consumableCount : retailCount;
    const quint32 namesMin = placed ? base + quint32(count * recordSize) : retailNamesBegin;
    const quint32 namesMax = placed ? p->layout.end : retailNamesEnd;
    if (count < retailCount || count > maximumCount)
        throw Error("Consumable count is outside its supported bounds");

    ConsumableData result;
    result.entries_.reserve(count);
    for (int id = 0; id < count; ++id) {
        ConsumableAsset a;
        a.record = rom.bytes().mid(at + id * recordSize, recordSize);
        if (a.record.size() != recordSize)
            throw Error("Consumable table is truncated");
        const quint32 pointer = u32(a.record, 0);
        if (pointer < namesMin || pointer >= namesMax)
            throw Error("Consumable name lies outside its allocation");
        const qsizetype start =
            placed ? qsizetype(at) + qsizetype(pointer - base) : qsizetype(pointer - ClassPlacement::residentDelta);
        const qsizetype stop = rom.bytes().indexOf(char(0), start);
        if (stop < start || stop - start > 128 || stop - start >= qsizetype(namesMax - pointer))
            throw Error("Unterminated consumable name");
        a.name = rom.bytes().mid(start, stop - start);
        validateConsumable(a);
        result.entries_.push_back(std::move(a));
    }
    return result;
}

ConsumableData ConsumableData::fromRecords(const QVector<QByteArray> &records) {
    ConsumableData result;
    result.entries_.reserve(records.size());
    for (int id = 0; id < records.size(); ++id) {
        if (records[id].size() != recordSize)
            throw Error("Consumable record size mismatch");
        result.entries_.push_back({records[id], QByteArray("Consumable ") + QByteArray::number(id)});
    }
    return result;
}

void ConsumableData::set(int id, const ConsumableAsset &a) {
    if (id < 0 || id >= entries_.size())
        throw Error("Consumable ID is outside its table");
    validateConsumable(a);
    entries_[id] = a;
}

int ConsumableData::append(int source, const QByteArray &name) {
    if (source < 1 || source >= entries_.size() || entries_.size() >= maximumCount)
        throw Error("Choose an existing consumable; IDs 1-254 are available");
    auto a = entries_[source];
    a.name = name;
    validateConsumable(a);
    entries_.push_back(std::move(a));
    return int(entries_.size()) - 1;
}

QByteArray ConsumableData::build(quint32 base) const {
    if (entries_.size() < retailCount || entries_.size() > maximumCount)
        throw Error("Consumable count is outside its supported bounds");
    QByteArray bytes;
    bytes.reserve(entries_.size() * (recordSize + 24));
    for (const auto &a : entries_)
        bytes += a.record;
    for (int id = 0; id < entries_.size(); ++id) {
        validateConsumable(entries_[id]);
        put32(bytes, id * recordSize, base + quint32(bytes.size()));
        bytes += entries_[id].name;
        bytes += char(0);
    }
    while (bytes.size() % 16)
        bytes.append(char(0));
    if (base % 16 || quint64(base) + quint64(bytes.size()) > 0x80800000ULL)
        throw Error("Expanded consumables exceed the permanent RDRAM allocation");
    return bytes;
}

QByteArray ConsumableData::buildSortNames(const Rom &rom) const {
    const int count = int(entries_.size());
    QByteArray table(count * 8, 0);
    // Preserve retail 8-byte sort-name prefix bytes for unrenamed 0..44 when available.
    const qsizetype retailAt = resourceBase + retailSortNamesKey;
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
    const auto retailData = ConsumableData::load(rom);
    // Populate 6-byte printable prefix for custom or renamed consumables and always NUL-terminate byte 6.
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
    // Recompute alphabetical sort rank (0..count-1) stored in byte 7 of each 8-byte SortName.
    QVector<QString> keys(count);
    for (int id = 0; id < count; ++id) {
        QString label = decodeText(entries_[id].name).simplified().toLower();
        keys[id] = label;
    }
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
        table[order[rank] * 8 + 7] = char(quint8(rank));

    const auto encoded = encodeLzss(table);
    if (decodeLzss(encoded, table.size()) != table)
        throw Error("Consumable sort-names compression failed readback");
    QByteArray container(8, 0);
    put32(container, 0, quint32(encoded.size() + 4));
    put32(container, 4, quint32(table.size()));
    container += encoded;
    while (container.size() % 16)
        container.append(char(-1));
    return container;
}
} // namespace lordly
