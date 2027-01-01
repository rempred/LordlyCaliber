#include "engine/class_data.h"
#include "engine/shiftable_manifest.h"
#include "engine/capacity_placement.h"
#include "engine/scenario_member_runtime.h"
#include "engine/class_text.h"
#include "engine/expanded_promotion_resource.h"
#include "engine/promotion.h"
#include "engine/shop_runtime.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMap>

namespace lordly {
static constexpr int retailCount = 165, recordSize = 72, appearanceSize = 6;
static constexpr quint32 nameRamStart = 0x8018febc, nameRamEnd = 0x80190378;
static constexpr qsizetype nameRomStart = 0x65dbc;
QJsonObject classRelocationCatalog() {
    QJsonObject result;
    QMap<int, QJsonObject> owners;
    QJsonObject bases;
    for (const auto path : {":/game/classes/relocations.json", ":/game/items/relocations.json"}) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
            throw Error("Missing record relocation catalog");
        auto catalog = QJsonDocument::fromJson(file.readAll()).object();
        if (result.isEmpty())
            result = catalog;
        const auto group = catalog["originalBases"].toObject();
        for (auto it = group.begin(); it != group.end(); ++it)
            bases[it.key()] = it.value();
        for (auto value : catalog["owners"].toArray()) {
            auto row = value.toObject();
            const int start = row["start"].toInt();
            // The cached resolver has one caller: dialogue texture loader EAD04.
            // Its byte IDs include NPCs 165–185, independently of added classes.
            // Keep the generated address inventory factual; classify the consumer here.
            if (start == 0x45bec) {
                auto refs = row["references"].toArray();
                for (int i = 0; i < refs.size(); ++i) {
                    auto ref = refs[i].toObject();
                    if (ref["group"] == "appearances") ref["group"] = "dialogueAppearances";
                    refs[i] = ref;
                }
                row["references"] = refs;
                bases["dialogueAppearances"] = double(0x8018ece0U);
            }
            if (owners.contains(start)) {
                auto prior = owners[start];
                if (prior["size"] != row["size"] || prior["retailSha256"] != row["retailSha256"])
                    throw Error("Record relocation owners disagree");
                auto refs = prior["references"].toArray();
                for (auto r : row["references"].toArray())
                    refs << r;
                prior["references"] = refs;
                owners[start] = prior;
            } else
                owners[start] = row;
        }
    }
    QJsonArray rows;
    for (const auto &o : owners)
        rows << o;
    result["owners"] = rows;
    result["originalBases"] = bases;
    return result;
}
static void validatePlacement(const ClassPlacement &p) {
    p.saves.validate();
    if (p.residentBytes) {
        const auto first =
            p.saves.installed() ? p.saves.endAddress() : ClassPlacement::residentBegin;
        if (p.residentAddress != first || p.residentAddress % 16 || p.residentBytes % 16 ||
            quint64(p.residentAddress) + p.residentBytes > ClassPlacement::residentEnd)
            throw Error("Resident extension overlaps saves or exceeds reclaimed class storage");
    } else if (p.residentAddress || p.residentChecksum) {
        throw Error("Empty resident extension has placement metadata");
    }
    const auto &l = p.layout;
    if ((l.items && (l.items % 16 || l.items < l.discovery + 32 || l.itemCount < 278 ||
                     l.itemCount > 511 || quint64(l.items) + 12 + l.itemCount * 32 >= l.end)) ||
        (!l.items && l.itemCount))
        throw Error("Invalid expanded item allocation");
    const bool hasBag = l.consumables != 0 || l.itemInventory != 0;
    const quint32 trailerBytes = (hasBag ? 32U : 0U) + (l.customFlags ? 32U : 0U) +
                                 (l.equipmentInventory ? 32U : 0U);
    if ((l.consumables && (l.consumables % 16 || l.consumables < l.discovery + 32 ||
                           l.consumableCount < 45 || l.consumableCount > 255 ||
                           quint64(l.consumables) + quint64(l.consumableCount) * 12 >=
                               quint64(l.end) - trailerBytes)) ||
        (!l.consumables && l.consumableCount))
        throw Error("Invalid expanded consumable allocation");
    if ((l.itemInventory && (!p.saves.installed() ||
                             (p.saves.version != 6 && p.saves.version < 8) || l.itemInventory % 16 ||
                             l.itemInventory < l.discovery + 32 || l.itemInventoryCapacity < 40 ||
                             l.itemInventoryCapacity > 254 ||
                             quint64(l.itemInventory) + quint64(l.itemInventoryCapacity) * 4 >
                                 quint64(l.end) - trailerBytes)) ||
        (!l.itemInventory && l.itemInventoryCapacity))
        throw Error("Invalid expanded consumable bag allocation");
    if ((l.equipmentInventory &&
         (!p.saves.installed() || p.saves.version < 9 || l.equipmentInventory % 16 ||
          l.equipmentInventory < l.discovery + 32 || l.equipmentInventoryCapacity < 279 ||
          l.equipmentInventoryCapacity > 510 ||
          quint64(l.equipmentInventory) + quint64(l.equipmentInventoryCapacity) * 4 >
              quint64(l.end) - trailerBytes)) ||
        (!l.equipmentInventory && l.equipmentInventoryCapacity))
        throw Error("Invalid expanded equipment inventory allocation");
    if (l.customFlags) {
        if (!p.saves.installed() || p.saves.version < 5 || l.customFlags % 16 ||
            l.customFlags < l.discovery + 32 || quint64(l.customFlags) + 64 > quint64(l.end) - trailerBytes)
            throw Error("Invalid custom story flag bank");
        for (const auto entry : {p.customFlagsGetter, p.customFlagsSetter})
            if (entry % 4 || entry < SavePlacement::ramAddress ||
                entry >= quint64(SavePlacement::ramAddress) + p.saves.codeBytes)
                throw Error("Custom flag service is outside permanent resident code");
    } else if (p.customFlagsGetter || p.customFlagsSetter) {
        throw Error("Custom flag services have no bank");
    }
    if (l.count < 165 || l.count > 256 || l.indexBase < 0x80243db0 || l.indexBase % 16 ||
        l.records != l.indexBase + 72 || l.appearances % 16 || l.aliases % 16 || l.names % 16 ||
        l.discovery % 16 || l.end % 16 || l.end > 0x80800000U ||
        l.appearances < quint64(l.records) + l.count * 72 ||
        l.aliases < quint64(l.appearances) + l.count * 6 ||
        l.names < quint64(l.aliases) + l.count || l.discovery <= l.names ||
        l.end < quint64(l.discovery) + 32 || p.directory != 0x80187e00 ||
        p.directoryCapacity != 10 || p.dataRomOffset < 0x2800000 || p.dataRomOffset % 16 ||
        quint64(p.dataRomOffset) + l.end - l.indexBase > 0x4000000 || !p.codeBytes ||
        p.codeBytes > ClassPlacement::codeCapacity || p.codeBytes % 4)
        throw Error("Unsupported relocated class layout");
    for (const auto entry : {p.bootEntry, p.heapEntry, p.secondaryEntry})
        if (entry % 4 || entry < ClassPlacement::codeRamAddress ||
            entry >= ClassPlacement::codeRamAddress + p.codeBytes)
            throw Error("Class initialization entry is outside its code allocation");
    if (p.bootEntry == p.heapEntry || p.bootEntry == p.secondaryEntry ||
        p.heapEntry == p.secondaryEntry)
        throw Error("Class initialization entries overlap");
    if (p.descriptionEntry && (!p.saves.installed() || p.descriptionEntry != classDescriptionReader))
        throw Error("Invalid class description reader");
}
QByteArray ClassPlacement::descriptor(const QByteArray &data, const QByteArray &code) const {
    validatePlacement(*this);
    if (data.size() != layout.end - layout.indexBase || code.size() != codeBytes)
        throw Error("Class allocation sizes disagree with their payloads");
    auto paddedCode = code;
    paddedCode.append(QByteArray(codeCapacity - code.size(), 0));
    QByteArray header(descriptorSize, 0);
    header.replace(0, 8, "LC05CLAS");
    const bool hasBag = layout.consumables != 0 || layout.itemInventory != 0;
    put32(header, 8,
          waveA                ? 8
          : hasBag             ? 7
          : layout.customFlags ? 6
          : layout.items       ? 5
          : residentBytes      ? 4
          : descriptionEntry   ? 3
          : saves.installed()  ? 2
                               : 1);
    put32(header, 12, dataRomOffset);
    put32(header, 16, quint32(data.size()));
    put32(header, 20, layout.count);
    put32(header, 24, layout.indexBase);
    put32(header, 28, layout.records);
    put32(header, 32, layout.appearances);
    put32(header, 36, layout.aliases);
    put32(header, 40, layout.names);
    put32(header, 44, layout.discovery);
    put32(header, 48, layout.end);
    put32(header, 52, crc32(data));
    put32(header, 56, crc32(paddedCode));
    put32(header, 60, bootEntry);
    put32(header, 64, heapEntry);
    put32(header, 68, secondaryEntry);
    put32(header, 72, directory);
    put32(header, 76, directoryCapacity);
    put32(header, 80, codeBytes);
    put32(header, 84, saves.codeBytes);
    put32(header, 88, saves.codeChecksum);
    put32(header, 92, saves.ownerChecksum);
    put32(header, 96, saves.version >= 2 ? saves.version : 0);
    put32(header, 100, descriptionEntry);
    put32(header, 104, residentAddress);
    put32(header, 108, residentBytes);
    put32(header, 112, residentChecksum);
    put32(header, 116, layout.items);
    put32(header, 120, layout.itemCount);
    put32(header, 124, crc32(header.first(124)));
    return header;
}
std::optional<QPair<quint32, quint32>> ClassPlacement::readRamRange(const QByteArray &image) {
    if (image.size() < qsizetype(descriptorRomOffset + descriptorSize))
        return std::nullopt;
    const auto header = image.mid(qsizetype(descriptorRomOffset), qsizetype(descriptorSize));
    if (!header.startsWith("LC05CLAS"))
        return std::nullopt;
    const auto version = u32(header, 8);
    if (version < 1 || version > 8 || u32(header, 124) != crc32(header.first(124)))
        throw Error("Unrecognized or damaged relocated class descriptor");
    const quint32 indexBase = u32(header, 24);
    const quint32 end = u32(header, 48);
    if (indexBase < 0x80243db0U || (indexBase & 15U) || end <= indexBase ||
        end > 0x80800000U || u32(header, 16) != end - indexBase)
        throw Error("Relocated class descriptor has an invalid RAM range");
    return QPair<quint32, quint32>{indexBase, end};
}
std::optional<ClassPlacement> ClassPlacement::read(const Rom &rom) {
    const auto header = rom.bytes().mid(descriptorRomOffset, descriptorSize);
    if (!header.startsWith("LC05CLAS"))
        return std::nullopt;
    const auto version = u32(header, 8);
    if (rom.revision() != 0 || header.size() != descriptorSize || version < 1 || version > 8 ||
        u32(header, 124) != crc32(header.first(124)) ||
        (version < 5 && header.mid(116, 8) != QByteArray(8, 0)) ||
        (version == 5 && !u32(header, 116)) ||
        (version < 4 && header.mid(104, 12) != QByteArray(12, 0)) ||
        (version == 4 && !u32(header, 108)) || (version < 3 && u32(header, 100)) ||
        (version == 3 && !u32(header, 100)) ||
        (version == 1 && header.mid(84, 16) != QByteArray(16, 0)) ||
        ((version == 2 || version == 3) && !u32(header, 84)) ||
        (version >= 4 && !u32(header, 84) && header.mid(84, 16) != QByteArray(16, 0)))
        throw Error("Unrecognized or damaged relocated class descriptor");
    ClassPlacement result;
    result.waveA = (version >= 8);
    auto &l = result.layout;
    result.dataRomOffset = u32(header, 12);
    l.count = int(u32(header, 20));
    l.indexBase = u32(header, 24);
    l.records = u32(header, 28);
    l.appearances = u32(header, 32);
    l.aliases = u32(header, 36);
    l.names = u32(header, 40);
    l.discovery = u32(header, 44);
    l.end = u32(header, 48);
    l.items = u32(header, 116);
    l.itemCount = int(u32(header, 120));
    result.bootEntry = u32(header, 60);
    result.heapEntry = u32(header, 64);
    result.secondaryEntry = u32(header, 68);
    result.descriptionEntry = u32(header, 100);
    result.directory = u32(header, 72);
    result.directoryCapacity = int(u32(header, 76));
    result.codeBytes = u32(header, 80);
    result.saves = {u32(header, 84), u32(header, 88), u32(header, 92)};
    result.saves.version = result.saves.installed() ? (u32(header, 96) ? u32(header, 96) : 1) : 0;
    result.residentAddress = u32(header, 104);
    result.residentBytes = u32(header, 108);
    result.residentChecksum = u32(header, 112);
    const auto shift = ShiftableManifest::read(rom);
    const bool waveACustomFlags =
        result.waveA || result.saves.version >= 7 ||
        (shift && (shift->customStoryFlags.value_or(false) ||
                   shift->shiftedScopes.contains("slab:cold-boot-loader-00040e80")));
    auto readCustomFlagsTrailer = [&](quint32 trailerEnd) {
        if (trailerEnd < l.indexBase + 32 ||
            quint64(result.dataRomOffset) + trailerEnd - l.indexBase > quint64(rom.bytes().size()))
            throw Error("Missing custom flag metadata");
        const auto metadata = rom.bytes().mid(result.dataRomOffset + trailerEnd - l.indexBase - 32, 32);
        if (!metadata.startsWith("LCFLAGS1") || u32(metadata, 20) != 256 || u32(metadata, 24) != 512 ||
            u32(metadata, 28) != crc32(metadata.first(28)))
            throw Error("Damaged custom story flag metadata");
        l.customFlags = u32(metadata, 8);
        result.customFlagsGetter = u32(metadata, 12);
        result.customFlagsSetter = u32(metadata, 16);
        if (!l.customFlags ||
            (!waveACustomFlags && (u32(rom.bytes(), flagGetterSlot) != result.customFlagsGetter ||
                                   u32(rom.bytes(), flagSetterSlot) != result.customFlagsSetter)))
            throw Error("Custom flag service table differs from its owner metadata");
        const qsizetype bankAt = result.dataRomOffset + l.customFlags - l.indexBase;
        const QByteArray bank = rom.bytes().mid(bankAt, 64);
        const bool hasDefaultCopy =
            quint64(l.customFlags) + 128 <= quint64(trailerEnd) - 32 &&
            bank == rom.bytes().mid(bankAt + 64, 64);
        if (bank != QByteArray(64, 0) && !hasDefaultCopy)
            throw Error("Custom story flag initial bank differs from its defaults table");
    };
    if (version == 6) {
        readCustomFlagsTrailer(l.end);
    } else if (version == 7 || version == 8) {
        auto readTail32 = [&](quint32 cursor) -> QByteArray {
            if (cursor < l.indexBase + 32 ||
                quint64(result.dataRomOffset) + cursor - l.indexBase > quint64(rom.bytes().size()))
                return {};
            return rom.bytes().mid(result.dataRomOffset + cursor - l.indexBase - 32, 32);
        };
        quint32 cursor = l.end;
        QByteArray tail32 = readTail32(cursor);
        if (version == 8 && tail32.startsWith("LCEQINV1")) {
            if (u32(tail32, 28) != crc32(tail32.first(28)))
                throw Error("Damaged equipment inventory metadata");
            l.equipmentInventory = u32(tail32, 8);
            l.equipmentInventoryCapacity = int(u32(tail32, 12));
            if (!l.equipmentInventory || l.equipmentInventoryCapacity < 279)
                throw Error("Empty equipment inventory metadata");
            cursor -= 32;
            tail32 = readTail32(cursor);
        }
        if (version == 7 || tail32.startsWith("LCBAG001")) {
            if (tail32.isEmpty())
                throw Error("Missing consumable bag metadata");
            if (!tail32.startsWith("LCBAG001") || u32(tail32, 28) != crc32(tail32.first(28)))
                throw Error("Damaged consumable bag metadata");
            l.consumables = u32(tail32, 8);
            l.consumableCount = int(u32(tail32, 12));
            l.itemInventory = u32(tail32, 16);
            l.itemInventoryCapacity = int(u32(tail32, 20));
            l.sortNamesKey = u32(tail32, 24);
            if (!l.consumables && !l.itemInventory)
                throw Error("Empty consumable bag metadata");
            cursor -= 32;
            tail32 = readTail32(cursor);
        }
        if (tail32.startsWith("LCFLAGS1")) {
            readCustomFlagsTrailer(cursor);
        }
    }
    validatePlacement(result);
    if (result.residentBytes &&
        crc32(rom.bytes().mid(result.residentAddress - residentDelta, result.residentBytes)) !=
            result.residentChecksum)
        throw Error("Resident extension differs from its declared allocation");
    result.saves.verify(rom.bytes());
    if (result.descriptionEntry) {
        const bool waveADesc =
            result.waveA ||
            (shift && (shift->shiftedScopes.contains("slab:cold-boot-loader-00040e80") ||
                       shift->shiftedScopes.contains("ovl_09")));
        if (!waveADesc) {
            const auto capacity = CapacityPlacement::read(rom);
            verifyClassDescriptionRouting(capacity ? capacity->canonical(rom).bytes() : rom.bytes(),
                                          result.descriptionEntry);
        }
    }
    if (u32(header, 16) != l.end - l.indexBase ||
        quint64(result.dataRomOffset) + u32(header, 16) > quint64(rom.bytes().size()) ||
        crc32(rom.bytes().mid(result.dataRomOffset, u32(header, 16))) != u32(header, 52) ||
        crc32(rom.bytes().mid(codeRomOffset, codeCapacity)) != u32(header, 56))
        throw Error("Relocated class data or initialization code has changed outside its rebuild");
    const auto slot =
        rom.bytes().mid(ExpandedPromotionResource::romOffset, ExpandedPromotionResource::slotSize);
    if (slot.size() == ExpandedPromotionResource::slotSize &&
        u32(slot, slot.size() - 64) == 0x4c43464d && u32(slot, slot.size() - 60) == 2) {
        const auto expanded = ExpandedPromotionResource::decode(slot);
        if (expanded.data.classCount != l.count)
            throw Error("Expanded class records and menus have different counts");
        if (expanded.isWaveA) {
            result.waveAPromotion = true;
        } else {
            expanded.inventory.requireComplete();
            expanded.inventory.verify(rom, ClassRuntimeInventory::dataBases(l));
            result.runtimeInventory = expanded.inventory.encode();
        }
    }
    return result;
}
QJsonArray classOwnerReferences(const QJsonObject &owner, const QByteArray &bytes,
                                const QMap<QString, quint32> &bases,
                                const QJsonObject &originalBases) {
    auto variants = promotionOwners()["owners"].toArray();
    variants.append(scenarioMemberOwner());
    for (const auto &variant : shopConsumerOwners()) variants.append(variant);
    for (const auto &value : variants) {
        const auto source = value.toObject();
        if (source["start"] != owner["start"] || source["size"] != owner["size"] ||
            !source.contains("cReferences"))
            continue;
        auto normalized = bytes;
        bool matches = bytes.size() == owner["size"].toInt();
        const auto references = source["cReferences"].toArray();
        for (const auto &entry : references) {
            const auto ref = entry.toObject();
            const auto group = ref["group"].toString();
            const auto hi = ref["high"].toInt(), lo = ref["low"].toInt();
            if (!bases.contains(group) || !originalBases.contains(group) || hi < 0 || lo < 0 ||
                hi + 4 > bytes.size() || lo + 4 > bytes.size()) {
                matches = false;
                break;
            }
            const auto high = u32(bytes, hi), low = u32(bytes, lo);
            const quint32 carry = low >> 26 == 13 ? 0 : 0x8000;
            const auto address = bases[group] + quint32(ref["addend"].toInt());
            const auto retail =
                quint32(originalBases[group].toDouble()) + quint32(ref["addend"].toInt());
            if (high >> 26 != 15 || (high & 65535) != (address + carry) >> 16 ||
                (low & 65535) != (address & 65535)) {
                matches = false;
                break;
            }
            put32(normalized, hi, (high & 0xffff0000U) | ((retail + carry) >> 16));
            put32(normalized, lo, (low & 0xffff0000U) | (retail & 65535));
        }
        if (matches && sha256(normalized) == source["cSourceSha256"].toString().toLatin1())
            return references;
    }
    return owner["references"].toArray();
}
static QByteArray transformReferences(const ClassPlacement &placement, const QByteArray &bytes,
                                      qsizetype romStart, bool canonical) {
    if (!placement.runtimeInventory.isEmpty()) {
        const auto inventory = ClassRuntimeInventory::decode(placement.runtimeInventory);
        for (const auto &record : inventory.owners)
            if (record.start == romStart) {
                const auto current = ClassRuntimeInventory::dataBases(placement.layout);
                const auto original = ClassRuntimeInventory::canonicalBases();
                return inventory.relocate(record.start, bytes, canonical ? current : original,
                                          canonical ? original : current);
            }
    }
    const auto catalog = classRelocationCatalog();
    const auto original = catalog["originalBases"].toObject();
    const QMap<QString, quint32> current = {
        {"classes", placement.layout.indexBase},
        {"appearances", placement.layout.appearances},
        {"dialogueAppearances", placement.layout.dialogueAppearances()},
        {"fieldSprites", placement.layout.fieldSprites()},
        {"directory", placement.directory},
        {"items", placement.layout.items ? placement.layout.items : 0x8018c400U}};
    auto result = bytes;
    for (const auto value : catalog["owners"].toArray()) {
        const auto owner = value.toObject();
        if (owner["start"].toInt() != romStart)
            continue;
        if (owner["size"].toInt() != bytes.size())
            throw Error("Class reference owner extent has changed");
        QMap<QString, quint32> bases = current;
        if (!canonical)
            for (auto it = bases.begin(); it != bases.end(); ++it)
                it.value() = quint32(original[it.key()].toDouble());
        const auto refs = classOwnerReferences(owner, bytes, bases, original);
        // Under Wave A classRuntime, shiftable owners (>= 0x39810) are bound by
        // ShiftableLinker rather than linkClassRuntime. Before shiftable-scopes runs
        // (or after restoreShiftedWrites), their bytes are already retail canonical.
        if (placement.waveA && canonical && romStart >= 0x39810) {
            bool allRetail = true;
            if (placement.layout.hasClassDialoguePortraits()) {
                for (const auto &v : owner["portraitWords"].toArray()) {
                    const auto rule = v.toObject();
                    if (u32(bytes, rule["offset"].toInt()) != quint32(rule["original"].toInteger())) {
                        allRetail = false;
                        break;
                    }
                }
            }
            for (const auto entry : refs) {
                if (!allRetail) break;
                const auto ref = entry.toObject();
                const auto group = ref["group"].toString();
                const auto hi = ref["high"].toInt(), lo = ref["low"].toInt();
                const auto high = u32(bytes, hi), low = u32(bytes, lo);
                const auto retail =
                    quint32(original[group].toDouble()) + quint32(ref["addend"].toInt());
                const quint32 carry = low >> 26 == 13 ? 0 : 0x8000;
                if (!current.contains(group) || high >> 26 != 15 ||
                    (high & 65535) != ((retail + carry) >> 16) ||
                    (low & 65535) != (retail & 65535)) {
                    allRetail = false;
                }
            }
            if (allRetail)
                return result;
        }
        if (placement.layout.hasClassDialoguePortraits()) {
            for (const auto &v : owner["portraitWords"].toArray()) {
                const auto rule = v.toObject();
                const int at = rule["offset"].toInt();
                if (u32(bytes, at) != quint32(rule[canonical ? "expanded" : "original"].toInteger()))
                    throw Error("Dialogue speaker code disagrees with the class allocation");
                put32(result, at, quint32(rule[canonical ? "original" : "expanded"].toInteger()));
            }
        }
        for (const auto entry : refs) {
            const auto ref = entry.toObject();
            const auto group = ref["group"].toString();
            const auto hi = ref["high"].toInt(), lo = ref["low"].toInt();
            const auto high = u32(bytes, hi), low = u32(bytes, lo);
            const auto relocated = current.value(group) + quint32(ref["addend"].toInt());
            const auto retail =
                quint32(original[group].toDouble()) + quint32(ref["addend"].toInt());
            const quint32 carry = low >> 26 == 13 ? 0 : 0x8000;
            const auto address = canonical ? relocated : retail;
            const bool fixed = ref["fixedAddress"].toBool();
            const auto target = canonical || fixed ? retail : relocated;
            const auto matches = [&](quint32 expected) {
                return (high & 65535) == (expected + carry) >> 16 &&
                       (low & 65535) == (expected & 65535);
            };
            // Older exports moved the boot BSS clear with the allocator directory.
            // Accept that exact historical placement for repair, always emit retail.
            if (!current.contains(group) || high >> 26 != 15 ||
                (!matches(address) && !(fixed && canonical && matches(retail))))
                throw Error(QString("Class reference does not match its relocation descriptor at z64 0x%1 (hi=0x%2)")
                                .arg(quint32(romStart), 0, 16)
                                .arg(quint32(romStart + hi), 0, 16));
            put32(result, hi, (high & 0xffff0000U) | ((target + carry) >> 16));
            put32(result, lo, (low & 0xffff0000U) | (target & 65535));
        }
    }
    return result;
}
QByteArray ClassPlacement::canonicalReferences(const QByteArray &bytes, qsizetype start) const {
    return transformReferences(*this, bytes, start, true);
}
QByteArray ClassPlacement::placedReferences(const QByteArray &bytes, qsizetype start) const {
    return transformReferences(*this, bytes, start, false);
}
void ClassData::validate(const ClassAsset &asset) {
    if (asset.fieldSpriteSlot > 80)
        throw Error("Squad leader sprite is outside the field sprite directory");
    if (asset.record.size() != recordSize || asset.appearance.size() != appearanceSize)
        throw Error("Class data needs a 72-byte record and a 6-byte appearance record");
    if (asset.name.isEmpty() || asset.name.contains(char(0)))
        throw Error("Class names must be nonempty encoded text without a terminator");
}
int ClassData::defaultPromotionClass(int id) const {
    if (id < 0 || id >= entries_.size())
        throw Error("Promotion refers to an unavailable class");
    if (!id) return 0;
    const auto &entry = entries_[id];
    const int link = u8(entry.record, 69);
    const int current = link ? link : id;
    // Same one-step selection as game/promotion/class-screen.c, using the
    // creation default rather than an existing character's saved current ID.
    return entry.namedAlias && link == current ? entry.namedAlias : current;
}
int ClassData::initialCurrentClass(int identity) const {
    if(identity<0 || identity>=entries_.size()) throw Error("Choose an available identity class");
    const int link=u8(entries_[identity].record,69);
    // Class zero is the Soldier-group placeholder, not an ordinary recruit.
    const int current=identity && link ? link : identity;
    if(current>=entries_.size()) throw Error("Default current class is unavailable");
    return current;
}
const QByteArray &ClassData::linkedRecord(int identity,int current) const {
    if(identity<0 || current<0 || identity>=entries_.size() || current>=entries_.size())
        throw Error("Character lookup refers to an unavailable class");
    return entries_[u8(entries_[identity].record,69)==current ? identity : current].record;
}
int ClassData::defaultEquipment(int identity,int current,int slot) const {
    if(slot<0 || slot>3) throw Error("Choose an equipment slot");
    // Accepted 43E88 / 43EDC / 43F30 / 43F84, full-record offsets 46..52.
    return u16(linkedRecord(identity,current),46+2*slot);
}
int ClassData::attack(int identity,int current,int row) const {
    if(row<0 || row>2) throw Error("Choose front, middle or rear");
    const int value=u8(linkedRecord(identity,current),55+2*row);
    // Accepted 44130: FF inherits once from the stored current class.
    return value==255 ? u8(entries_[current].record,55+2*row) : value;
}
int ClassData::attackCount(int identity,int current,int row) const {
    if(row<0 || row>2) throw Error("Choose front, middle or rear");
    const int value=u8(linkedRecord(identity,current),56+2*row);
    // Accepted 44238; count inheritance is independent of action inheritance.
    return value==255 ? u8(entries_[current].record,56+2*row) : value;
}
int ClassData::unitSize(int primary, int secondary) const {
    if (primary < 0 || secondary < 0 || primary >= entries_.size() || secondary >= entries_.size())
        throw Error("Character size refers to an unavailable class");
    // Resident ROM43D1C..43D70: retain the primary class when its declared
    // secondary matches; otherwise use the character's independent secondary.
    const int selected = u8(entries_[primary].record, 69) == secondary ? primary : secondary;
    return u8(entries_[selected].record, unitSizeOffset);
}
int ClassData::carryingCapacity(int primary, int secondary) const {
    if (primary < 0 || secondary < 0 || primary >= entries_.size() || secondary >= entries_.size())
        throw Error("Character carrying capacity refers to an unavailable class");
    // Resident ROM43100..43154 uses the same pair selection as the size getter.
    const int selected = u8(entries_[primary].record, 69) == secondary ? primary : secondary;
    return u8(entries_[selected].record, itemCapacityOffset);
}
int ClassData::movementType(int primary, int secondary) const {
    if (primary < 0 || secondary < 0 || primary >= entries_.size() || secondary >= entries_.size())
        throw Error("Character movement type refers to an unavailable class");
    // Resident ROM43AD8..43B2C: full-record offset44 is body byte32.
    const int selected = u8(entries_[primary].record, 69) == secondary ? primary : secondary;
    return u8(entries_[selected].record, movementTypeOffset);
}
int ClassData::commandType(int primary, int secondary) const {
    if (primary < 0 || secondary < 0 || primary >= entries_.size() || secondary >= entries_.size())
        throw Error("Character command type refers to an unavailable class");
    // Resident ROM43DC4..43E18: same primary/secondary selection, header byte6.
    const int selected = u8(entries_[primary].record, 69) == secondary ? primary : secondary;
    return u8(entries_[selected].record, commandTypeOffset);
}
int ClassData::unitMovementType(const QVector<QPair<int, int>> &members,
                                const QByteArray &sourcePriority) const {
    const auto &priority=movementPriority_.isEmpty()?sourcePriority:movementPriority_;
    if (members.size() > 5 || priority.size() < 7 || priority.size() > 254)
        throw Error("Unit movement requires up to five members and the ROM priority table");
    QVector<int> types(5, 0);
    for (int i = 0; i < members.size(); ++i)
        types[i] = movementType(members[i].first, members[i].second);
    // Resident ROM40F88..40FF0 searches the table in order and falls back to7.
    for (auto type : priority)
        if (types.contains(quint8(type)))
            return quint8(type);
    return 7;
}
ClassData ClassData::loadRetail(const Rom &rom) {
    rom.requireSupported();
    if (rom.revision() != 0)
        throw Error("Relocatable class data currently supports US Rev 0");
    ClassData result;
    // Some readers form an index base 72 bytes before class zero. These bytes
    // belong to preceding native data, not an extra class. Retain them exactly.
    result.personalNames_ = PersonalNames::retail(rom);
    result.prefix_ = rom.bytes().mid(0x5dacc, recordSize);
    result.dialogueTail_ = rom.bytes().mid(0x64be0 + retailCount * appearanceSize,
                                         (256 - retailCount) * appearanceSize);
    if (result.prefix_.size() != recordSize)
        throw Error("Truncated class table prefix");
    for (int id = 0; id < retailCount; ++id) {
        ClassAsset entry;
        entry.record = rom.bytes().mid(0x5db14 + id * recordSize, recordSize);
        entry.appearance = rom.bytes().mid(0x64be0 + id * appearanceSize, appearanceSize);
        entry.namedAlias = u8(rom.bytes(), 0xdbe18 + id);
        entry.fieldSpriteSlot = u8(rom.bytes(), 0x14e074 + id);
        const qsizetype flagsAt = qsizetype(resourceBase + retailClassFlagsKey) + 4 + (id - 1);
        entry.classFlags =
            (id > 0 && flagsAt < rom.bytes().size()) ? u8(rom.bytes(), flagsAt) : quint8(0);
        const auto address = u32(entry.record, 0);
        if (address < nameRamStart || address >= nameRamEnd)
            throw Error("Class name pointer requires a different runtime layout");
        const auto begin = nameRomStart + (address - nameRamStart);
        const auto end = rom.bytes().indexOf(char(0), begin);
        if (end < begin || end >= nameRomStart + (nameRamEnd - nameRamStart))
            throw Error("Class name is not terminated within its owned pool");
        entry.name = rom.bytes().mid(begin, end - begin);
        validate(entry);
        result.entries_.push_back(std::move(entry));
    }
    return result;
}
ClassData ClassData::load(const Rom &rom) {
    rom.requireSupported();
    const auto placement = ClassPlacement::read(rom);
    if (!placement)
        return loadRetail(rom);
    const auto &l = placement->layout;
    const auto bytes = rom.bytes().mid(placement->dataRomOffset, l.end - l.indexBase);
    ClassData result;
    result.prefix_ = bytes.first(72);
    result.dialogueTail_ = l.dialogueAppearances() == l.appearances
        ? rom.bytes().mid(0x64be0 + retailCount * appearanceSize,
                          (256 - retailCount) * appearanceSize)
        : bytes.mid(l.dialogueAppearances() - l.indexBase + retailCount * appearanceSize,
                    (256 - retailCount) * appearanceSize);
    const auto manifest = ShiftableManifest::read(rom);
    const auto flags = manifest && manifest->classFlagsKey ? qsizetype(resourceBase) + manifest->classFlagsKey : 0;
    if (flags && (flags < 0x2800000 || flags + 4 + l.count - 1 > rom.bytes().size() ||
                  u32(rom.bytes(), flags) != quint32((l.count + 2) & ~3)))
        throw Error("Invalid expanded class flags resource");
    const auto namesOffset = l.names - l.indexBase;
    if (bytes.mid(namesOffset, 8) == "LCNAMES1") {
        const auto size = u32(bytes, namesOffset + 8);
        if (size > l.discovery - l.names) throw Error("Personal names exceed class storage");
        const auto metadata = bytes.mid(namesOffset, size);
        result.personalNames_ = PersonalNames::read(metadata, l.names);
        PersonalNames::verifyOwner(rom, metadata);
    } else result.personalNames_ = PersonalNames::retail(rom);
    for (int id = 0; id < l.count; ++id) {
        ClassAsset entry;
        entry.record = bytes.mid(l.records - l.indexBase + id * 72, 72);
        entry.appearance = bytes.mid(l.appearances - l.indexBase + id * 6, 6);
        entry.namedAlias = u8(bytes, l.aliases - l.indexBase + id);
        if (l.fieldSprites() != ClassDataLayout::retailFieldSprites)
            entry.fieldSpriteSlot = u8(bytes, l.fieldSprites() - l.indexBase + id);
        else if (id < retailCount)
            entry.fieldSpriteSlot = u8(rom.bytes(), 0x14e074 + id);
        if (id == 0) {
            entry.classFlags = 0;
        } else if (flags) {
            entry.classFlags = u8(rom.bytes(), flags + 4 + id - 1);
        } else if (id < retailCount) {
            const qsizetype flagsAt = qsizetype(resourceBase + retailClassFlagsKey) + 4 + (id - 1);
            entry.classFlags = flagsAt < rom.bytes().size() ? u8(rom.bytes(), flagsAt) : quint8(0x30);
        } else {
            entry.classFlags = 0x30;
        }
        const auto pointer = u32(entry.record, 0);
        if (pointer < l.names || pointer >= l.discovery)
            throw Error("Relocated class name pointer is outside the names allocation");
        const auto start = pointer - l.indexBase;
        const auto end = bytes.indexOf(char(0), start);
        if (end < start || end >= l.discovery - l.indexBase)
            throw Error("Relocated class name is not terminated within the names allocation");
        entry.name = bytes.mid(start, end - start);
        validate(entry);
        result.entries_.push_back(std::move(entry));
    }
    return result;
}
ClassData ClassData::fromRecords(const QVector<QByteArray> &records,
                                 const QByteArray &movementPriority) {
    ClassData result;
    result.movementPriority_ = movementPriority;
    result.entries_.reserve(records.size());
    for (int id = 0; id < records.size(); ++id) {
        if (records[id].size() != recordSize)
            throw Error("Class record size mismatch");
        ClassAsset entry;
        entry.record = records[id];
        entry.appearance = QByteArray(appearanceSize, 0);
        entry.name = QByteArray("Class ") + QByteArray::number(id);
        result.entries_.push_back(std::move(entry));
    }
    return result;
}
int ClassData::append(int templateId, const QByteArray &encodedName) {
    if (templateId < 0 || templateId >= entries_.size())
        throw Error("Class template is outside the current table");
    if (entries_.size() >= maximumCount)
        throw Error("Class IDs 0–254 are available (255 is reserved as the empty slot sentinel)");
    auto entry = entries_[templateId];
    entry.name = encodedName;
    // Zero means that a character's secondary class defaults to its own ID.
    // A new ID must retain the linked template's owner for body construction;
    // the class-copy match still selects the new class's independent records.
    if (!u8(entry.record, 69) && (templateId == 10 || templateId == 25 || templateId == 123))
        put8(entry.record, 69, quint8(templateId));
    validate(entry);
    entries_.push_back(std::move(entry));
    return int(entries_.size()) - 1;
}
void ClassData::set(int id, const ClassAsset &asset) {
    if (id < 0 || id >= entries_.size())
        throw Error("Class ID is outside the current table");
    validate(asset);
    entries_[id] = asset;
}
int ClassData::dialogueClass(int identity) const {
    const int index = identity & (entries_.size() > retailCount ? 511 : 255);
    if (index < retailCount) return index;
    if (index >= 256 && index - 256 < entries_.size()) return index - 256;
    return -1;
}
quint16 ClassData::dialoguePortraitToken(int identity, int selector) const {
    if (selector < 0 || selector > 1) throw Error("Invalid dialogue portrait variant");
    const int id = dialogueClass(identity);
    if (id >= 0) return u16(entries_[id].appearance, selector * 2);
    const int index = identity & 511;
    if (entries_.size() > retailCount && index >= 256) return 0;
    return u16(dialogueTail_, ((identity & 255) - retailCount) * appearanceSize + selector * 2);
}
ClassDataImage ClassData::build(quint32 ramBase, quint32 ramEnd) const {
    if (entries_.size() < retailCount || entries_.size() > 256 || prefix_.size() != recordSize ||
        dialogueTail_.size() != (256 - retailCount) * appearanceSize)
        throw Error("Invalid class table");
    if ((ramBase & 15) || ramBase < 0x80000000U || ramEnd > 0x80800000U || ramBase >= ramEnd)
        throw Error("Class data needs an aligned allocation within N64 RDRAM");
    ClassDataImage result;
    auto &layout = result.layout;
    layout.indexBase = ramBase;
    layout.count = int(entries_.size());
    quint64 cursor = ramBase;
    auto allocate = [&](quint64 size, quint32 alignment) {
        cursor = (cursor + alignment - 1) & ~quint64(alignment - 1);
        if (cursor > ramEnd || size > quint64(ramEnd) - cursor)
            throw Error("Rebuilt class data exceeds its available RDRAM allocation");
        const auto address = quint32(cursor);
        cursor += size;
        return address;
    };
    allocate(recordSize, 16);
    layout.records = allocate(entries_.size() * recordSize, 4);
    layout.appearances = allocate(entries_.size() * appearanceSize, 16);
    const auto dialogueAppearances = allocate(256 * appearanceSize, 16);
    if (entries_.size() > retailCount) {
        allocate(256 * appearanceSize, 16); // Tagged roster portrait, slot 256 + class ID.
        allocate(256, 16);
    }
    layout.aliases = allocate(entries_.size(), 16);
    layout.names = allocate(0, 16);
    const auto personal = personalNames_.build(layout.names);
    allocate(personal.size(), 16);
    QMap<QByteArray, quint32> pointers;
    QVector<quint32> namePointers;
    for (const auto &entry : entries_) {
        validate(entry);
        if (!pointers.contains(entry.name))
            pointers[entry.name] = allocate(quint64(entry.name.size()) + 1, 4);
        namePointers.push_back(pointers[entry.name]);
    }
    // Reserve all 256 discovery bits so adding rows does not change the saved
    // extension width. Initialization/loading is owned by the runtime, not by
    // authored class data.
    layout.discovery = allocate(32, 16);
    layout.end = allocate(0, 16);
    result.bytes = QByteArray(layout.end - ramBase, char(0));
    result.bytes.replace(0, prefix_.size(), prefix_);
    result.bytes.replace(layout.names - ramBase, personal.size(), personal);
    result.bytes.replace(dialogueAppearances - ramBase + retailCount * appearanceSize,
                         dialogueTail_.size(), dialogueTail_);
    for (int id = 0; id < entries_.size(); ++id) {
        const auto &entry = entries_[id];
        auto record = entry.record;
        put32(record, 0, namePointers[id]);
        result.bytes.replace(layout.records - ramBase + id * recordSize, recordSize, record);
        result.bytes.replace(layout.appearances - ramBase + id * appearanceSize, appearanceSize,
                             entry.appearance);
        if (id < retailCount)
            result.bytes.replace(dialogueAppearances - ramBase + id * appearanceSize,
                                 appearanceSize, entry.appearance);
        if (layout.hasClassDialoguePortraits())
            result.bytes.replace(dialogueAppearances - ramBase + (256 + id) * appearanceSize,
                                 appearanceSize, entry.appearance);
        put8(result.bytes, layout.aliases - ramBase + id, entry.namedAlias);
        if (layout.fieldSprites() != ClassDataLayout::retailFieldSprites)
            put8(result.bytes, layout.fieldSprites() - ramBase + id, entry.fieldSpriteSlot);
    }
    for (auto it = pointers.begin(); it != pointers.end(); ++it)
        result.bytes.replace(it.value() - ramBase, it.key().size(), it.key());
    return result;
}
QByteArray ClassData::buildClassFlags(const Rom &rom) const {
    Q_UNUSED(rom);
    const int count = int(entries_.size());
    if (count <= 1)
        throw Error("Class flags table requires at least one class");
    // Uncompressed resource container [u32 payloadSize][payloadSize bytes], padded to 16 bytes.
    // Round payloadSize up to a 4-byte multiple for safe N64 PI DMA alignment.
    const int rawBytes = count - 1;
    const int payloadSize = (rawBytes + 3) & ~3;
    QByteArray payload(payloadSize, char(0));
    for (int id = 1; id < count; ++id)
        payload[id - 1] = char(entries_[id].classFlags);
    QByteArray container(4, 0);
    put32(container, 0, quint32(payloadSize));
    container += payload;
    while (container.size() % 16)
        container.append(char(-1));
    return container;
}
} // namespace lordly
