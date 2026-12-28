#include "engine/avatar_library.h"
#include "engine/resource.h"
#include "engine/shiftable_manifest.h"
#include <QSet>
#include <algorithm>
namespace lordly {
const QVector<QPair<int, int>> &AvatarLibrary::sites() {
    static const QVector<QPair<int, int>> result{
        {0x45afc, 0x45b00}, {0x45b6c, 0x45b70}, {0x45c58, 0x45c5c}};
    return result;
}
namespace {
quint32 keyFrom(quint32 high, quint32 low) {
    const auto reg = (high >> 16) & 31, key = ((high & 65535) << 16) | (low & 65535);
    if ((high & 0xffe00000U) != 0x3c000000U || !reg || (low >> 26) != 13 ||
        ((low >> 21) & 31) != reg || ((low >> 16) & 31) != reg || !key || key >= 0x10000000 ||
        key % 2)
        throw Error("Unrecognized avatar directory resource operand");
    return key;
}
} // namespace
QByteArray AvatarLibrary::canonicalOwner(QByteArray code, qsizetype start) {
    for (const auto &[hi, lo] : sites()) {
        if (hi < start || lo < start || hi + 4 > start + code.size() ||
            lo + 4 > start + code.size())
            continue;
        const auto high = u32(code, hi - start), low = u32(code, lo - start);
        keyFrom(high, low);
        put32(code, hi - start, (high & 0xffff0000) | (retailKey >> 16));
        put32(code, lo - start, (low & 0xffff0000) | (retailKey & 65535));
    }
    return code;
}
void AvatarLibrary::validateRelocations(const Rom &rom) {
    if (rom.revision())
        return;
    if (rom.bytes().mid(descriptorOffset, 8) == "LC05AVTR") {
        load(rom);
        return;
    }
    const auto shift = ShiftableManifest::read(rom);
    for (const auto &[hi, lo] : sites()) {
        if (shift && (shift->overlapsWriteSpan(hi, 4) || shift->overlapsWriteSpan(lo, 4)))
            continue;
        if ((((u32(rom.bytes(), hi) & 65535) << 16) | (u32(rom.bytes(), lo) & 65535)) !=
            retailKey) {
            load(rom);
            return;
        }
    }
}
AvatarLibrary AvatarLibrary::load(const Rom &rom) {
    rom.requireSupported();
    if (rom.revision())
        throw Error("Avatars currently require US revision zero");
    AvatarLibrary result;
    result.rom_ = rom;
    const auto descriptor = rom.bytes().mid(descriptorOffset, descriptorSize);
    const bool waveADesc = descriptor.startsWith("LC05AVTR") &&
                           descriptor.size() == descriptorSize &&
                           u32(descriptor, 8) == 2;
    const auto shift = ShiftableManifest::read(rom);
    if (!waveADesc) {
        for (const auto &[hi, lo] : sites()) {
            if (shift && (shift->overlapsWriteSpan(hi, 4) || shift->overlapsWriteSpan(lo, 4)))
                continue;
            const auto key = keyFrom(u32(rom.bytes(), hi), u32(rom.bytes(), lo));
            if (result.key_ && result.key_ != key)
                throw Error("Avatar directory owners disagree");
            result.key_ = key;
        }
    }
    if (!result.key_) {
        if (descriptor.startsWith("LC05AVTR") && descriptor.size() == descriptorSize)
            result.key_ = u32(descriptor, 12) - resourceBase;
        else
            result.key_ = retailKey;
    }
    const auto at = result.key_ + resourceBase, size = u32(rom.bytes(), at);
    if (size < 4 || size % 4 || size > 8192 * 4 ||
        quint64(at) + 4 + size > quint64(rom.bytes().size()))
        throw Error("Avatar directory exceeds the packed selector domain");
    for (quint32 i = 0; i < size / 4; ++i) {
        const auto key = u32(rom.bytes(), at + 4 + i * 4);
        if ((i == 0 && key != 0) ||
            (i > 0 && (!key || key % 2 || key >= 0x10000000 ||
                       quint64(resourceBase) + key + 8 > quint64(rom.bytes().size()))))
            throw Error("Invalid avatar bundle resource key");
        result.members_.append(key);
    }
    if (descriptor.startsWith("LC05AVTR")) {
        const quint32 descVersion = descriptor.size() == descriptorSize ? u32(descriptor, 8) : 0;
        if (descriptor.size() != descriptorSize || (descVersion != 1 && descVersion != 2) ||
            u32(descriptor, 20) != result.members_.size() ||
            descriptor.mid(24, 40) != QByteArray(40, 0))
            throw Error("Unsupported native avatar descriptor");
        AvatarPlacement placement{u32(descriptor, 12), u32(descriptor, 16), descriptor.mid(64, 32)};
        if (placement.offset < 0x2800000 || placement.offset % 16 || !placement.allocation ||
            placement.allocation % 16 ||
            quint64(placement.offset) + placement.allocation > quint64(rom.bytes().size()) ||
            quint64(placement.offset) + placement.allocation > 0x4000000 ||
            at != placement.offset ||
            QByteArray::fromHex(sha256(rom.bytes().mid(placement.offset, placement.allocation))) !=
                placement.hash)
            throw Error("Native avatar allocation or hash is invalid");
        quint32 cursor = placement.offset + 4 + size;
        auto padding = [&] {
            const auto next = (cursor + 15U) & ~15U;
            if (next > placement.offset + placement.allocation ||
                rom.bytes().mid(cursor, next - cursor) != QByteArray(next - cursor, char(-1)))
                throw Error("Native avatar padding was modified");
            cursor = next;
        };
        padding();
        QSet<quint32> owned;
        for (const auto key : result.members_) {
            const auto address = resourceBase + key;
            if (address >= placement.offset && address < placement.offset + placement.allocation)
                owned.insert(address);
        }
        auto addresses = owned.values();
        std::sort(addresses.begin(), addresses.end());
        for (const auto address : addresses) {
            const auto stored = u32(rom.bytes(), address);
            if (address != cursor || stored < 4 || stored > 8192 ||
                quint64(address) + 4 + stored > quint64(placement.offset) + placement.allocation)
                throw Error("Native avatar resources overlap or leave unclaimed data");
            result.bundle(result.members_.indexOf(address - resourceBase));
            cursor += 4 + stored;
            padding();
        }
        if (cursor != placement.offset + placement.allocation)
            throw Error("Native avatar allocation contains unreferenced data");
        result.placement_ = placement;
    }
    return result;
}
QByteArray AvatarLibrary::storedBundle(int member) const {
    bundle(member);
    const auto at = resourceBase + members_[member];
    return rom_.bytes().mid(at, u32(rom_.bytes(), at) + 4);
}
const AvatarBundle &AvatarLibrary::bundle(int member) const {
    if (member < 1 || member >= members_.size())
        throw Error("Avatar member index is outside the current directory");
    const auto key = members_[member];
    if (!bundles_.contains(key)) {
        const auto at = resourceBase + key, stored = u32(rom_.bytes(), at),
                   decoded = u32(rom_.bytes(), at + 4);
        if (stored < 4 || stored > 8192 || decoded < 2080 || decoded > 3200 ||
            (decoded - 1920) % 160)
            throw Error("Avatar bundle dimensions are unsupported");
        const auto data = Resource::load(rom_, at, qsizetype(stored) + 4).decoded;
        AvatarBundle bundle;
        bundle.indices = data.first(1920);
        for (const auto index : bundle.indices)
            if (quint8(index) >= 80)
                throw Error("Avatar pixel index exceeds its 80-color palette");
        for (qsizetype pos = 1920; pos < data.size(); pos += 160) {
            const auto palette = data.mid(pos, 160);
            for (int i = 0; i < 80; ++i)
                if (!(u16(palette, i * 2) & 1))
                    throw Error("Avatar palette contains unsupported transparent colors");
            bundle.palettes.append(palette);
        }
        bundles_.insert(key, std::move(bundle));
    }
    return bundles_.constFind(key).value();
}
QByteArray AvatarLibrary::palette(quint16 token) const {
    if (!token)
        return {};
    const auto &source = bundle(token >> 3);
    if ((token & 7) >= source.palettes.size())
        throw Error("Avatar palette ordinal exceeds its bundle");
    return source.palettes[token & 7];
}
QByteArray AvatarLibrary::words(quint16 token) const {
    if (!token)
        return {};
    const auto colors = palette(token);
    const auto &source = bundle(token >> 3);
    QByteArray result(3840, 0);
    for (int i = 0; i < 1920; ++i)
        put16(result, i * 2, u16(colors, u8(source.indices, i) * 2));
    return result;
}
QImage AvatarLibrary::image(quint16 token) const {
    QImage image(40, 48, QImage::Format_RGBA8888);
    image.fill(Qt::transparent);
    if (!token)
        return image;
    const auto data = words(token);
    auto expand = [](int n) { return (n * 255 + 15) / 31; };
    for (int y = 0; y < 48; ++y)
        for (int x = 0; x < 40; ++x) {
            const auto word = u16(data, (y * 40 + x) * 2);
            image.setPixelColor(
                x, y,
                {expand(word >> 11), expand((word >> 6) & 31), expand((word >> 1) & 31), 255});
        }
    return image;
}
} // namespace lordly
