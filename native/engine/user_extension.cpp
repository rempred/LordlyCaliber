#include "engine/user_extension.h"
#include "engine/promotion.h"

namespace lordly {

std::optional<UserExtensionPlacement> UserExtensionPlacement::read(const Rom &rom) {
    const auto &b = rom.bytes();
    if (b.size() < descriptorOffset + descriptorSize || b.mid(descriptorOffset, 8) != "LC06UEXT")
        return {};
    const auto h = b.mid(descriptorOffset, descriptorSize);
    if (u32(h, 8) != 1 || crc32(h.first(92)) != u32(h, 92))
        throw Error("User Expansion Pak descriptor checksum failed");
    UserExtensionPlacement p;
    p.romOffset = u32(h, 12);
    p.ramAddress = u32(h, 16);
    p.loadBytes = u32(h, 20);
    p.bssBytes = u32(h, 24);
    const quint32 expectedCrc = u32(h, 28);
    const QByteArray expectedSha = h.mid(32, 32);
    p.moduleCount = u32(h, 64);
    if (p.ramAddress != ramBase || !p.loadBytes || (p.romOffset & 15U) || (p.loadBytes & 15U) ||
        (p.bssBytes & 15U) || p.romOffset < 0x2800000U ||
        quint64(p.romOffset) + p.loadBytes > quint64(b.size()) ||
        quint64(p.loadBytes) + p.bssBytes > ramCapacity)
        throw Error("User Expansion Pak allocation is outside supported bounds");
    p.payload = b.mid(qsizetype(p.romOffset), qsizetype(p.loadBytes));
    if (crc32(p.payload) != expectedCrc || QByteArray::fromHex(sha256(p.payload)) != expectedSha)
        throw Error("User Expansion Pak payload checksum failed");
    return p;
}

QByteArray UserExtensionPlacement::remove(const Rom &rom) {
    const auto prior = read(rom);
    if (!prior)
        return rom.bytes();
    auto b = rom.bytes();
    b.replace(descriptorOffset, descriptorSize, QByteArray(descriptorSize, char(-1)));
    b.replace(qsizetype(prior->romOffset), qsizetype(prior->loadBytes),
              QByteArray(qsizetype(prior->loadBytes), char(-1)));
    while (b.size() > 0x2800000 && quint8(b.back()) == 0xff)
        b.chop(1);
    while (b.size() % 16)
        b.append(char(-1));
    return b;
}

QByteArray UserExtensionPlacement::descriptor() const {
    if (ramAddress != ramBase || !loadBytes || (romOffset & 15U) || (loadBytes & 15U) ||
        (bssBytes & 15U) || romOffset < 0x2800000U || quint32(payload.size()) != loadBytes ||
        quint64(loadBytes) + bssBytes > ramCapacity)
        throw Error("Invalid User Expansion Pak descriptor layout");
    QByteArray h(descriptorSize, 0);
    h.replace(0, 8, "LC06UEXT");
    put32(h, 8, 1);
    put32(h, 12, romOffset);
    put32(h, 16, ramAddress);
    put32(h, 20, loadBytes);
    put32(h, 24, bssBytes);
    put32(h, 28, crc32(payload));
    h.replace(32, 32, QByteArray::fromHex(sha256(payload)));
    put32(h, 64, moduleCount);
    put32(h, 92, crc32(h.first(92)));
    return h;
}

} // namespace lordly
