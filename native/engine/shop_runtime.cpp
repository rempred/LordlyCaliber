#include "engine/shop_runtime.h"
#include "engine/capacity_placement.h"
#include "engine/mission_tables.h"
#include "engine/weapon_types.h"
#include "engine/class_data.h"
#include "engine/promotion.h"
#include "engine/shiftable_manifest.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <algorithm>

namespace lordly {
QJsonArray shopConsumerOwners() {
    QFile file(":/game/shops/consumers.json");
    if (!file.open(QIODevice::ReadOnly)) throw Error("Missing C shop consumer catalog");
    return QJsonDocument::fromJson(file.readAll()).object()["owners"].toArray();
}
QJsonObject shopRuntimeCatalog() {
    QFile file(":/game/shops/owners.json");
    if (!file.open(QIODevice::ReadOnly))
        throw Error("Missing shop runtime catalog");
    return QJsonDocument::fromJson(file.readAll()).object();
}
quint32 rebuiltShopInstruction(const QJsonObject &patch) {
    const auto word = quint32(patch["original"].toDouble());
    const auto kind = patch["kind"].toString();
    if (kind == "nop")
        return 0;
    if (kind == "guardCall")
        return 0x0c000000U |
               (((ShopPlacement::producerOffset + ShopPlacement::slabDelta + 72) >> 2) & 0x3ffffff);
    if (kind == "guardArgs")
        return (2U << 21) | (4U << 16) | (4U << 11) | 36U;
    if (kind == "guardBranch")
        return (4U << 26) | (2U << 21) | ((0x197f18 - 0x197d74 - 4) / 4);
    if (kind == "store")
        return (word & 0x03ffffffU) | (41U << 26); // sh
    if (kind == "load")
        return (word & 0x03ffffffU) | (37U << 26); // lhu
    if (kind == "index")
        return (word & ~0x7c0U) | (1U << 6);
    if (kind == "offset" || kind == "stride")
        return word - 2;
    throw Error("Unrecognized shop instruction transformation");
}
QByteArray ShopPlacement::canonicalReferences(const QByteArray &owner, qsizetype start) const {
    if (version >= 5) return owner; // Complete C variant; no instruction-patch normalization.
    auto result = owner;
    for (const auto &value : shopRuntimeCatalog()["patches"].toArray()) {
        const auto patch = value.toObject();
        if (patch["version"].toInt(1) > version)
            continue;
        const auto site = patch["site"].toInt();
        if (site < start || site + 4 > start + owner.size())
            continue;
        if (u32(result, site - start) != rebuiltShopInstruction(patch))
            throw Error("Shop reader changed outside its rebuild");
        put32(result, site - start, quint32(patch["original"].toDouble()));
    }
    return result;
}
void verifyShopRuntime(const Rom &rom, int version) {
    rom.requireSupported();
    if (rom.revision() != 0)
        throw Error("Shop rebuilding currently supports US Rev 0");
    QByteArray restoredBytes;
    std::optional<Rom> restoredRom;
    if (const auto shift = ShiftableManifest::read(rom);
        shift && shift->shiftedScopes.contains("slab:scenario-loader-001977e0")) {
        restoredBytes = rom.bytes();
        ShiftableManifest::restoreShiftedWrites(restoredBytes, *shift);
        restoredRom.emplace(Rom::fromBytes(restoredBytes));
    }
    const Rom &targetRom = restoredRom ? *restoredRom : rom;
    const auto classes = ClassPlacement::read(targetRom);
    const auto capacity = CapacityPlacement::read(targetRom);
    for (const auto &value : shopRuntimeCatalog()["owners"].toArray()) {
        const auto owner = value.toObject();
        const auto start = owner["start"].toInt(), size = owner["size"].toInt();
        auto bytes = MissionTables::canonicalCode(targetRom, start, size);
        if (capacity) {
            for (const auto &patch : capacity->patches) {
                const auto first = std::max<qsizetype>(start, patch.site);
                const auto last = std::min<qsizetype>(start + size, patch.site + patch.before.size());
                if (first < last)
                    bytes.replace(first - start, last - first,
                                  patch.before.mid(first - patch.site, last - first));
            }
        }
        bytes = canonicalWeaponTypeText(targetRom, bytes, start);
        if (bytes.size() != size)
            throw Error("Truncated shop runtime owner");
        // Version 4 owns the complete accepted-C stock function; its descriptor
        // checks that body separately, including the selection guard.
        if (version >= 4 && start == ShopPlacement::stockOffset) {
            if (crc32(bytes) != u32(targetRom.bytes(), ShopPlacement::descriptorOffset + 32))
                throw Error("Shop stock function differs from its rebuild");
            continue;
        }
        if (classes)
            bytes = classes->canonicalReferences(bytes, start);
        if (version >= 5) {
            bool recognized = false;
            for (const auto &v : shopConsumerOwners()) {
                const auto variant = v.toObject();
                if (variant["start"].toInt() != start) continue;
                recognized = sha256(bytes) == variant["sha256"].toString().toLatin1();
                for (const auto &t : variant["tables"].toArray()) {
                    const auto table = t.toObject();
                    recognized &= sha256(targetRom.bytes().mid(table["start"].toInt(), table["size"].toInt())) ==
                        table["sha256"].toString().toLatin1();
                }
            }
            if (!recognized) throw Error("C shop consumer or switch table differs from its rebuild");
            continue;
        }
        if (version) {
            bytes = ShopPlacement{0, version}.canonicalReferences(bytes, start);
            if (start == 0x19be40)
                bytes.replace(ShopPlacement::producerOffset - start, ShopPlacement::producerSize,
                              QByteArray(ShopPlacement::producerSize, 0));
        }
        const auto expected = owner[version ? "maskedSha256" : "retailSha256"].toString();
        if (sha256(bytes) != expected.toLatin1())
            throw Error("Unrecognized shop runtime at z64 " + QString::number(start, 16) +
                        "; this ROM's shop patch requires import support");
    }
    if (version < 5)
        for (const auto &v : shopConsumerOwners())
            for (const auto &t : v.toObject()["tables"].toArray()) {
                const auto table = t.toObject();
                if (sha256(targetRom.bytes().mid(table["start"].toInt(), table["size"].toInt())) !=
                    table["retailSha256"].toString().toLatin1())
                    throw Error("Shop switch table changed outside its rebuild");
            }
}
std::optional<ShopPlacement> ShopPlacement::read(const Rom &rom) {
    const auto header = rom.bytes().mid(descriptorOffset, descriptorSize);
    if (!header.startsWith("LC05SHOP"))
        return std::nullopt;
    const quint32 version = u32(header, 8);
    if (header.size() != descriptorSize || (version < 1 || version > 6) ||
        u32(header, 20) < rowCount || u32(header, 20) > 256 ||
        (version < 3 && u32(header, 20) != rowCount) ||
        u32(header, 16) != rowSize * u32(header, 20) || u32(header, 24) != rowSize ||
        (version < 4 || version == 6 ? header.mid(36, 24) != QByteArray(24, 0)
                                     : header.mid(44, 16) != QByteArray(16, 0)) ||
        u32(header, 60) != crc32(header.first(60)))
        throw Error("Damaged shop placement descriptor");
    ShopPlacement result{u32(header, 12), int(version), int(u32(header, 20))};
    if (result.offset < 0x2800000 || result.offset % 16 ||
        quint64(result.offset) + result.byteSize() > 0x4000000 ||
        quint64(result.offset) + result.byteSize() > quint64(rom.bytes().size()) ||
        crc32(rom.bytes().mid(result.offset, result.byteSize())) != u32(header, 28))
        throw Error("Shop data or producer differs from its declared placement");
    if (result.version == 6) {
        if (u32(header, 32) != 0)
            throw Error("Damaged Wave A shop placement descriptor");
        return result;
    }
    if (crc32(MissionTables::canonicalCode(rom, result.version < 4 ? producerOffset : stockOffset,
                                           result.version < 4 ? producerSize : stockSize)) != u32(header, 32))
        throw Error("Shop data or producer differs from its declared placement");
    if (result.version >= 4) {
        const auto hi = u32(header, 36), lo = u32(header, 40);
        if (hi % 4 || lo % 4 || hi >= guardOffset - stockOffset || lo >= guardOffset - stockOffset)
            throw Error("Shop inventory reference lies outside its function");
        const auto high = u32(rom.bytes(), stockOffset + hi), low = u32(rom.bytes(), stockOffset + lo);
        if ((high >> 26) != 15 || (low >> 26) != 9 ||
            ((high >> 16) & 31) != ((low >> 21) & 31) ||
            quint32((high << 16) + qint16(low)) != result.offset)
            throw Error("Shop stock function references a different inventory allocation");
    } else {
        if (u32(rom.bytes(), producerOffset) != (0x2c680000U | quint32(result.count)))
            throw Error("Shop producer uses a different shop count");
        if (u32(rom.bytes(), producerOffset + 36) != (0x3c040000U | ((result.offset + 0x8000) >> 16)) ||
            u32(rom.bytes(), producerOffset + 40) != (0x24840000U | (result.offset & 65535)))
            throw Error("Shop producer references a different inventory allocation");
    }
    verifyShopRuntime(rom, result.version);
    return result;
}
} // namespace lordly
