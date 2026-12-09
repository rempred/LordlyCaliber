#include "engine/action_text.h"
#include "engine/class_data.h"
#include "engine/class_text.h"
#include "engine/location_text.h"
#include "engine/promotion.h"
#include "engine/weapon_types.h"
#include <array>

namespace lordly {
namespace {
constexpr std::array<std::pair<int, int>, 3> funcPairs{{{1080, 1088}, {1184, 1192}, {1292, 1300}}};
constexpr int directoryWordOffset =
    int(ActionTextPlacement::directoryWord - ActionTextPlacement::directoryOwnerOffset);
const QByteArray funcRetailSha256 =
    "a04c60ee7ff8633a05d0ca172a7802be8fd3f134a65bc1796d3e2f0e94260f10";
const QByteArray directoryRetailSha256 =
    "0c9671e8cfe5d9e1454dc7c87ec849ff7f1262b7107795835264338678735937";

std::optional<ActionTextPlacement> readHeader(const Rom &rom) {
    if (rom.revision() != 0)
        return std::nullopt;
    const auto header =
        rom.bytes().mid(ActionTextPlacement::descriptorOffset, ActionTextPlacement::descriptorSize);
    if (!header.startsWith("LCACTX01"))
        return std::nullopt;
    if (header.size() != ActionTextPlacement::descriptorSize || u32(header, 8) != 1 ||
        u32(header, 60) != crc32(header.first(60)) || header.mid(36, 24) != QByteArray(24, 0))
        throw Error("Damaged action description placement descriptor");
    ActionTextPlacement result{u32(header, 12), u32(header, 16), u32(header, 20), u32(header, 24)};
    if (result.offset < 0x2800000 || result.offset % 16 || result.allocation < 16 ||
        result.allocation % 16 || quint64(result.offset) + result.allocation > 0x4000000 ||
        quint64(result.offset) + result.allocation > quint64(rom.bytes().size()) ||
        result.decodedSize > 0x80000 || result.count < quint32(ActionTextPlacement::retailCount) ||
        result.count > quint32(ActionTextPlacement::maximumCount))
        throw Error("Action description placement exceeds its bounds");
    return result;
}

QByteArray relocateFuncOwner(QByteArray bytes, quint32 before, quint32 after) {
    if (bytes.size() != ActionTextPlacement::funcOwnerSize)
        throw Error("Truncated action description owner");
    for (const auto &[high, low] : funcPairs) {
        if (u32(bytes, high) != (0x3c050000U | (before >> 16)) ||
            u32(bytes, low) != (0x34a50000U | (before & 65535)))
            throw Error("Action description reference changed outside its rebuild");
        put32(bytes, high, 0x3c050000U | (after >> 16));
        put32(bytes, low, 0x34a50000U | (after & 65535));
    }
    return bytes;
}

QByteArray relocateDirectoryOwner(QByteArray bytes, quint32 before, quint32 after) {
    if (bytes.size() != ActionTextPlacement::directoryOwnerSize)
        throw Error("Truncated action description directory owner");
    if (u32(bytes, directoryWordOffset) != before)
        throw Error("Action description directory changed outside its rebuild");
    put32(bytes, directoryWordOffset, after);
    return bytes;
}

void verifyOwners(const Rom &rom, quint32 key) {
    const auto classes = ClassPlacement::read(rom);
    {
        constexpr auto start = ActionTextPlacement::funcOwnerOffset;
        auto bytes = rom.bytes().mid(start, ActionTextPlacement::funcOwnerSize);
        bytes = LocationTextPlacement::canonicalReferences(rom, bytes, start);
        bytes = canonicalWeaponTypeText(rom, bytes, start);
        if (classes)
            bytes = classes->canonicalReferences(bytes, start);
        bytes = ClassTextPlacement::canonicalDescriptorReferences(rom, bytes, start);
        bytes = relocateFuncOwner(bytes, key, ActionTextPlacement::retailKey);
        if (sha256(bytes) != funcRetailSha256)
            throw Error("Unrecognized action description owner");
    }
    {
        constexpr auto start = ActionTextPlacement::directoryOwnerOffset;
        auto bytes = rom.bytes().mid(start, ActionTextPlacement::directoryOwnerSize);
        bytes = LocationTextPlacement::canonicalReferences(rom, bytes, start);
        bytes = canonicalWeaponTypeText(rom, bytes, start);
        if (classes)
            bytes = classes->canonicalReferences(bytes, start);
        bytes = ClassTextPlacement::canonicalDescriptorReferences(rom, bytes, start);
        bytes = relocateDirectoryOwner(bytes, key, ActionTextPlacement::retailKey);
        if (sha256(bytes) != directoryRetailSha256)
            throw Error("Unrecognized action description directory owner");
    }
}
} // namespace

QByteArray ActionTextPlacement::canonicalReferences(const Rom &rom, QByteArray bytes,
                                                    qsizetype start) {
    const auto header = readHeader(rom);
    if (!header)
        return bytes;
    const quint32 key = header->offset - keyBase;
    if (start == funcOwnerOffset && bytes.size() == funcOwnerSize)
        return relocateFuncOwner(std::move(bytes), key, retailKey);
    if (start == directoryOwnerOffset && bytes.size() == directoryOwnerSize)
        return relocateDirectoryOwner(std::move(bytes), key, retailKey);
    return bytes;
}

std::optional<ActionTextPlacement> ActionTextPlacement::read(const Rom &rom) {
    const auto header = readHeader(rom);
    if (!header)
        return std::nullopt;
    const auto rawHeader = rom.bytes().mid(descriptorOffset, descriptorSize);
    const auto bytes = rom.bytes().mid(header->offset, header->allocation);
    if (crc32(bytes) != u32(rawHeader, 28) || u32(bytes, 0) != header->allocation - 4 ||
        u32(bytes, 4) != header->decodedSize)
        throw Error("Relocated action descriptions changed outside their rebuild");
    const auto resource = Resource::load(rom, header->offset, header->allocation);
    if (crc32(resource.decoded) != u32(rawHeader, 32) ||
        resource.decoded.count("\r\n") != header->count)
        throw Error("Relocated action description contents disagree with their descriptor");
    verifyOwners(rom, header->offset - keyBase);
    return header;
}

QByteArray linkActionText(const Rom &rom, const QByteArray &compiled, int count) {
    rom.requireSupported();
    if (rom.revision() != 0 || count < ActionTextPlacement::retailCount ||
        count > ActionTextPlacement::maximumCount || compiled.size() > 0x80000 ||
        compiled.count("\r\n") != count || !compiled.endsWith("\r\n"))
        throw Error("Unsupported action description bank");
    const auto prior = ActionTextPlacement::read(rom);
    const auto previousKey =
        prior ? prior->offset - ActionTextPlacement::keyBase : ActionTextPlacement::retailKey;
    verifyOwners(rom, previousKey);
    const auto stream = encodeLzss(compiled);
    const auto allocation = quint32((stream.size() + 8 + 15) & ~qsizetype(15));
    const bool tail =
        prior && quint64(prior->offset) + prior->allocation == quint64(rom.bytes().size());
    const auto offset = prior && (allocation <= prior->allocation || tail)
                            ? prior->offset
                            : quint32((rom.bytes().size() + 15) & ~qsizetype(15));
    if (offset < 0x2800000 || quint64(offset) + allocation > 0x4000000)
        throw Error("Action descriptions exceed the cartridge address range");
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
    QByteArray descriptor(ActionTextPlacement::descriptorSize, 0);
    descriptor.replace(0, 8, "LCACTX01");
    put32(descriptor, 8, 1);
    put32(descriptor, 12, offset);
    put32(descriptor, 16, allocation);
    put32(descriptor, 20, quint32(compiled.size()));
    put32(descriptor, 24, count);
    put32(descriptor, 28, crc32(container));
    put32(descriptor, 32, crc32(compiled));
    put32(descriptor, 60, crc32(descriptor.first(60)));
    image.replace(ActionTextPlacement::descriptorOffset, descriptor.size(), descriptor);
    const quint32 nextKey = offset - ActionTextPlacement::keyBase;
    image.replace(ActionTextPlacement::funcOwnerOffset, ActionTextPlacement::funcOwnerSize,
                  relocateFuncOwner(
                      image.mid(ActionTextPlacement::funcOwnerOffset, ActionTextPlacement::funcOwnerSize),
                      previousKey, nextKey));
    image.replace(ActionTextPlacement::directoryOwnerOffset, ActionTextPlacement::directoryOwnerSize,
                  relocateDirectoryOwner(
                      image.mid(ActionTextPlacement::directoryOwnerOffset,
                                ActionTextPlacement::directoryOwnerSize),
                      previousKey, nextKey));
    const auto reopened = Rom::fromBytes(image);
    const auto placement = ActionTextPlacement::read(reopened);
    if (!placement || Resource::load(reopened, offset, allocation).decoded != compiled)
        throw Error("Relocated action description readback failed");
    return image;
}
} // namespace lordly
