#include "engine/class_text.h"
#include "engine/action_text.h"
#include "engine/location_text.h"
#include "engine/weapon_types.h"
#include "engine/class_data.h"
#include "engine/promotion.h"
#include "engine/shiftable_manifest.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>

namespace lordly {
static QJsonArray owners(const QString &kind = "owners", ClassTextKind bank = ClassTextKind::Classes) {
    const QString path = bank == ClassTextKind::Items        ? ":/game/items/text-owners.json"
                         : bank == ClassTextKind::Consumables ? ":/game/consumables/text-owners.json"
                                                              : ":/game/classes/text-owners.json";
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        throw Error("Missing class description resource catalog");
    return QJsonDocument::fromJson(file.readAll()).object()[kind].toArray();
}
static QPair<quint32, quint32> bankCountBounds(ClassTextKind bank) {
    if (bank == ClassTextKind::Items)
        return {278U, 511U};
    if (bank == ClassTextKind::Consumables)
        return {50U, 255U};
    return {225U, 316U};
}
void verifyClassDescriptionRouting(const QByteArray &image, quint32 entry) {
    for (const auto &value : owners("routingOwners")) {
        const auto owner = value.toObject();
        const auto bytes = image.mid(owner["start"].toInt(), owner["size"].toInt());
        if (bytes.size() != owner["size"].toInt() ||
            sha256(bytes) != owner[entry ? "compiledSha256" : "retailSha256"].toString().toLatin1())
            throw Error("Unrecognized class description routing owner");
    }
}

void installClassDescriptionRouting(QByteArray &image, quint32 previousEntry,
                                    const QMap<quint32, QByteArray> &code) {
    verifyClassDescriptionRouting(image, previousEntry);
    for (const auto &value : owners("routingOwners")) {
        const auto owner = value.toObject();
        const auto start = owner["start"].toInt();
        const auto bytes = code.value(start);
        if (bytes.size() != owner["extent"].toInt())
            throw Error("Incomplete class description C owner");
        image.replace(start, bytes.size(), bytes);
    }
    verifyClassDescriptionRouting(image, classDescriptionReader);
}
static QByteArray relocate(const QJsonObject &owner, QByteArray bytes, quint32 before,
                           quint32 after) {
    if (bytes.size() != owner["size"].toInt())
        throw Error("Truncated description resource owner");
    if (owner.contains("word")) {
        const auto at = owner["word"].toInt();
        if (u32(bytes, at) != before)
            throw Error("Description resource table changed outside its rebuild");
        put32(bytes, at, after);
    } else {
        const auto high = owner["high"].toInt(), low = owner["low"].toInt();
        if (u32(bytes, high) != (0x3c050000U | (before >> 16)) ||
            u32(bytes, low) != (0x34a50000U | (before & 65535)))
            throw Error("Help resource reference changed outside its rebuild");
        put32(bytes, high, 0x3c050000U | (after >> 16));
        put32(bytes, low, 0x34a50000U | (after & 65535));
    }
    return bytes;
}
static void verifyOwners(const Rom &rom, quint32 key, ClassTextKind bank) {
    const auto classes = ClassPlacement::read(rom);
    const auto shiftManifest = ShiftableManifest::read(rom);
    const quint32 retailBankKey = ClassTextPlacement::descriptorOffsetFor(bank) - ClassTextPlacement::keyBase;
    for (const auto &value : owners("owners", bank)) {
        const auto owner = value.toObject();
        const auto start = owner["start"].toInt();
        if (shiftManifest &&
            shiftManifest->overlapsWriteSpan(quint32(start), quint32(owner["size"].toInt())))
            continue;
        auto bytes = rom.bytes().mid(start, owner["size"].toInt());
        bytes = LocationTextPlacement::canonicalReferences(rom, bytes, start);
        bytes = ActionTextPlacement::canonicalReferences(rom, bytes, start);
        bytes = canonicalWeaponTypeText(rom, bytes, start);
        if (classes)
            bytes = classes->canonicalReferences(bytes, start);
        bytes = relocate(owner, bytes, key, retailBankKey);
        for (const auto otherBank : {ClassTextKind::Classes, ClassTextKind::Items, ClassTextKind::Consumables}) {
            if (otherBank == bank)
                continue;
            const auto otherDescOff = ClassTextPlacement::descriptorOffsetFor(otherBank);
            const auto other = rom.bytes().mid(otherDescOff, ClassTextPlacement::descriptorSize);
            if (!other.startsWith("LC05TEXT"))
                continue;
            for (const auto &otherValue : owners("owners", otherBank)) {
                const auto sibling = otherValue.toObject();
                if (sibling["start"].toInt() == start)
                    bytes = relocate(sibling, bytes, u32(other, 12) - ClassTextPlacement::keyBase,
                                     otherDescOff - ClassTextPlacement::keyBase);
            }
        }
        if (sha256(bytes) != owner["retailSha256"].toString().toLatin1())
            throw Error("Unrecognized description resource owner");
    }
}
QByteArray ClassTextPlacement::canonicalReferences(const QByteArray &bytes, qsizetype start) const {
    for (const auto &value : owners("owners", kind)) {
        const auto owner = value.toObject();
        if (owner["start"].toInt() == start)
            return relocate(owner, bytes, offset - keyBase, descriptorOffsetFor(kind) - keyBase);
    }
    return bytes;
}
std::optional<ClassTextPlacement> ClassTextPlacement::read(const Rom &rom, ClassTextKind kind) {
    const auto header = rom.bytes().mid(descriptorOffsetFor(kind), descriptorSize);
    if (!header.startsWith("LC05TEXT"))
        return std::nullopt;
    if (rom.revision() != 0 || header.size() != descriptorSize || u32(header, 8) != 1 ||
        u32(header, 60) != crc32(header.first(60)) || header.mid(36, 24) != QByteArray(24, 0))
        throw Error("Damaged description placement descriptor");
    ClassTextPlacement result{u32(header, 12), u32(header, 16), u32(header, 20), u32(header, 24),
                              kind, kind == ClassTextKind::Items};
    const auto [minCount, maxCount] = bankCountBounds(kind);
    if (result.offset < 0x2800000 || result.offset % 16 || result.allocation < 16 ||
        result.allocation % 16 || quint64(result.offset) + result.allocation > 0x4000000 ||
        quint64(result.offset) + result.allocation > quint64(rom.bytes().size()) ||
        result.decodedSize > 0x80000 || result.count < minCount || result.count > maxCount)
        throw Error("Description placement exceeds its bounds");
    const auto bytes = rom.bytes().mid(result.offset, result.allocation);
    if (crc32(bytes) != u32(header, 28) || u32(bytes, 0) != result.allocation - 4 ||
        u32(bytes, 4) != result.decodedSize)
        throw Error("Relocated descriptions changed outside their rebuild");
    const auto resource = Resource::load(rom, result.offset, result.allocation);
    if (crc32(resource.decoded) != u32(header, 32) ||
        resource.decoded.count("\r\n") != result.count)
        throw Error("Relocated description contents disagree with their descriptor");
    verifyOwners(rom, result.offset - keyBase, kind);
    return result;
}
QByteArray linkClassText(const Rom &rom, const QByteArray &compiled, int count, ClassTextKind kind) {
    rom.requireSupported();
    const auto [minCount, maxCount] = bankCountBounds(kind);
    if (rom.revision() != 0 || count < int(minCount) || count > int(maxCount) ||
        compiled.size() > 0x80000 || compiled.count("\r\n") != count || !compiled.endsWith("\r\n"))
        throw Error("Unsupported description bank");
    const auto prior = ClassTextPlacement::read(rom, kind);
    const auto descriptorOffset = ClassTextPlacement::descriptorOffsetFor(kind);
    const auto retailKey = descriptorOffset - ClassTextPlacement::keyBase;
    const auto previousKey = prior ? prior->offset - ClassTextPlacement::keyBase : retailKey;
    verifyOwners(rom, previousKey, kind);
    const auto stream = encodeLzss(compiled);
    const auto allocation = quint32((stream.size() + 8 + 15) & ~qsizetype(15));
    const bool tail =
        prior && quint64(prior->offset) + prior->allocation == quint64(rom.bytes().size());
    const auto offset = prior && (allocation <= prior->allocation || tail)
                            ? prior->offset
                            : quint32((rom.bytes().size() + 15) & ~qsizetype(15));
    if (offset < 0x2800000 || quint64(offset) + allocation > 0x4000000)
        throw Error("Descriptions exceed the cartridge address range");
    auto image = rom.bytes();
    if (prior)
        image.replace(prior->offset, prior->allocation, QByteArray(prior->allocation, char(-1)));
    if (tail && offset == prior->offset)
        image.resize(offset);
    if (quint64(image.size()) < quint64(offset) + allocation)
        image.append(QByteArray(offset + allocation - image.size(), char(-1)));
    QByteArray container(allocation, 3);
    put32(container, 0, allocation - 4);
    put32(container, 4, quint32(compiled.size()));
    container.replace(8, stream.size(), stream);
    image.replace(offset, allocation, container);
    QByteArray descriptor(ClassTextPlacement::descriptorSize, 0);
    descriptor.replace(0, 8, "LC05TEXT");
    put32(descriptor, 8, 1);
    put32(descriptor, 12, offset);
    put32(descriptor, 16, allocation);
    put32(descriptor, 20, quint32(compiled.size()));
    put32(descriptor, 24, count);
    put32(descriptor, 28, crc32(container));
    put32(descriptor, 32, crc32(compiled));
    put32(descriptor, 60, crc32(descriptor.first(60)));
    image.replace(descriptorOffset, descriptor.size(), descriptor);
    for (const auto &value : owners("owners", kind)) {
        const auto owner = value.toObject();
        const auto start = owner["start"].toInt(), size = owner["size"].toInt();
        image.replace(start, size,
                      relocate(owner, image.mid(start, size), previousKey,
                               offset - ClassTextPlacement::keyBase));
    }
    const auto reopened = Rom::fromBytes(image);
    const auto placement = ClassTextPlacement::read(reopened, kind);
    if (!placement || Resource::load(reopened, offset, allocation).decoded != compiled)
        throw Error("Relocated description readback failed");
    return image;
}
QByteArray ClassTextPlacement::canonicalDescriptorReferences(const Rom &rom, QByteArray bytes,
                                                             qsizetype start) {
    if (rom.revision() != 0)
        return bytes;
    for (const auto bank : {ClassTextKind::Classes, ClassTextKind::Items, ClassTextKind::Consumables}) {
        const auto descOffset = descriptorOffsetFor(bank);
        const auto header = rom.bytes().mid(descOffset, descriptorSize);
        if (!header.startsWith("LC05TEXT"))
            continue;
        for (const auto &value : owners("owners", bank)) {
            const auto owner = value.toObject();
            if (owner["start"].toInt() == start && owner["size"].toInt() == bytes.size())
                bytes = relocate(owner, bytes, u32(header, 12) - keyBase, descOffset - keyBase);
        }
    }
    return bytes;
}
QByteArray ClassTextPlacement::canonicalAll(const Rom &rom, QByteArray bytes, qsizetype start) {
    bytes = LocationTextPlacement::canonicalReferences(rom, bytes, start);
    bytes = ActionTextPlacement::canonicalReferences(rom, bytes, start);
    for (const auto bank : {ClassTextKind::Classes, ClassTextKind::Items, ClassTextKind::Consumables}) {
        const auto p = read(rom, bank);
        if (p)
            bytes = p->canonicalReferences(bytes, start);
    }
    return bytes;
}
} // namespace lordly
