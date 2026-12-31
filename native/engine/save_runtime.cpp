#include "engine/save_runtime.h"
#include "engine/mission_runtime.h"
#include "engine/promotion.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
namespace lordly {
QJsonObject saveRuntimeCatalog() {
    QFile file(":/game/classes/save-owners.json");
    if (!file.open(QIODevice::ReadOnly))
        throw Error("Missing save runtime owner catalog");
    return QJsonDocument::fromJson(file.readAll()).object();
}
quint32 saveRuntimeOwnerChecksum(const QByteArray &rom, quint32 version) {
    const auto catalog = saveRuntimeCatalog();
    auto ranges = catalog["owners"].toArray();
    ranges.append(catalog["callbacks"]);
    if (version >= 2 && version < 7)
        for (const auto value : catalog["pakOwners"].toArray())
            ranges.append(value);
    if (version >= 3 && version < 7)
        for (const auto value : catalog["lifecycleOwners"].toArray())
            ranges.append(value);
    if (version >= 4 && version < 7)
        for (const auto value : catalog["suspendMenuOwners"].toArray())
            ranges.append(value);
    QByteArray data;
    for (const auto value : ranges) {
        const auto row = value.toObject();
        const int start = row["start"].toInt(), size = row["size"].toInt();
        auto bytes = rom.mid(start, size);
        if (bytes.size() != size)
            throw Error("Truncated save runtime owner");
        if (start <= missionExitDispatch && missionExitDispatch + 16 <= start + size)
            bytes.replace(missionExitDispatch - start, 16, canonicalMissionExitCode(rom));
        data += bytes;
    }
    return crc32(data);
}
void SavePlacement::validate() const {
    if ((!codeBytes && (codeChecksum || ownerChecksum || version)) || codeBytes > capacity ||
        codeBytes % 4 || (codeBytes && (version < 1 || version > 9)))
        throw Error("Unsupported expanded save code allocation");
}
void SavePlacement::verify(const QByteArray &rom) const {
    validate();
    if (!installed())
        return;
    if (crc32(rom.mid(romAddress, codeBytes)) != codeChecksum ||
        saveRuntimeOwnerChecksum(rom, version) != ownerChecksum)
        throw Error("Expanded save code or dispatch changed outside its rebuild");
    auto entry = [&](quint32 address) {
        if (address % 4 || address < ramAddress || address >= ramAddress + codeBytes)
            throw Error("Expanded save entry is outside its code allocation");
    };
    const auto catalog = saveRuntimeCatalog();
    for (const auto value : catalog["owners"].toArray()) {
        const auto at = value.toObject()["start"].toInt();
        const auto word = u32(rom, at);
        if (word >> 26 != 2 || u32(rom, at + 4))
            throw Error("Invalid expanded save entry dispatch");
        entry(0x80000000U | ((word & 0x3ffffffU) << 2));
    }
    const auto table = catalog["callbacks"].toObject()["start"].toInt();
    entry(u32(rom, table + 28 + 8));
    for (int i = 0; i < 3; ++i)
        entry(u32(rom, table + 4 * 28 + i * 4));
    if (u32(rom, table + 4 * 28 + 12) != 0x1844 ||
        rom.mid(table + 4 * 28 + 16, 12) != QByteArray(12, 0))
        throw Error("Expanded discovery callback has an invalid record allocation");
    if (version == 5 || (version >= 6 && u32(rom, table + 5 * 28) != 0)) {
        for (int i = 0; i < 3; ++i)
            entry(u32(rom, table + 5 * 28 + i * 4));
        if (u32(rom, table + 5 * 28 + 12) != 0x1864 ||
            rom.mid(table + 5 * 28 + 16, 12) != QByteArray(12, 0))
            throw Error("Custom story flag callback has an invalid record allocation");
    }
    if (version == 6 || version == 8 || (version >= 9 && u32(rom, table + 6 * 28) != 0)) {
        for (int i = 0; i < 3; ++i)
            entry(u32(rom, table + 6 * 28 + i * 4));
        if (u32(rom, table + 6 * 28 + 12) != 0x18a4)
            throw Error("Consumable bag callback has an invalid record allocation");
        if (rom.mid(table + 6 * 28 + 16, 12) != QByteArray(12, 0)) {
            entry(u32(rom, table + 6 * 28 + 16));
            entry(u32(rom, table + 6 * 28 + 20));
            const quint32 qoff = u32(rom, table + 6 * 28 + 24);
            if (qoff != 0x3298U && qoff != 21000U)
                throw Error("Consumable bag quick callback has an invalid record allocation");
        }
    }
    if (version >= 9) {
        for (int i = 0; i < 3; ++i)
            entry(u32(rom, table + 7 * 28 + i * 4));
        if (u32(rom, table + 7 * 28 + 12) != 0x1ad4 ||
            rom.mid(table + 7 * 28 + 16, 12) != QByteArray(12, 0))
            throw Error("Equipment inventory callback has an invalid record allocation");
    }
    if (version >= 2 && version < 7)
        for (const auto value : catalog["pakOwners"].toArray()) {
            const auto row = value.toObject();
            const auto start = row["start"].toInt(), size = row["size"].toInt();
            int calls = 0;
            for (int at = start; at < start + size; at += 4) {
                const auto word = u32(rom, at);
                if (word >> 26 == 3) {
                    const quint32 target = 0x80000000U | ((word & 0x3ffffffU) << 2);
                    if (target >= ramAddress && target < ramAddress + codeBytes)
                        ++calls;
                }
            }
            if (calls != 1)
                throw Error("Controller Pak owner is missing its compiled save call");
        }
    if (version >= 3 && version < 7)
        for (const auto value : catalog["lifecycleOwners"].toArray()) {
            const auto word = u32(rom, value.toObject()["call"].toInt());
            if (word >> 26 != 3)
                throw Error("Invalid expanded new-game reset call");
            entry(0x80000000U | ((word & 0x3ffffffU) << 2));
        }
    if (version >= 4 && version < 7)
        for (const auto value : catalog["suspendMenuOwners"].toArray()) {
            const auto row = value.toObject();
            const auto word = u32(rom, row["call"].toInt());
            if (word >> 26 != 3 || u32(rom, row["resultDelay"].toInt()))
                throw Error("Invalid suspend save-failure guard");
            entry(0x80000000U | ((word & 0x3ffffffU) << 2));
        }
}
} // namespace lordly
