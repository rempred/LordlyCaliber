#include "engine/body_selection.h"
#include "engine/shiftable_manifest.h"
namespace lordly {
int BodySelectionImage::count(const Rom &rom) {
    const auto header = rom.bytes().mid(descriptorOffset, descriptorSize);
    if (header == QByteArray(descriptorSize, char(-1))) {
        if (const auto manifest = ShiftableManifest::read(rom);
            manifest && manifest->shiftedScopes.contains("ovl_10"))
            return manifest->posePrivateCount.value_or(0);
    }
    const auto code = rom.bytes().mid(offset, size);
    if (header == QByteArray(descriptorSize, char(-1)))
        return sha256(code) == "a3041f08dc09df1b4afc1a769aede3cd0d9e5644d56e903c99c06396813fb1d3"
                   ? 0
                   : -1;
    if (header.size() != descriptorSize || header.left(8) != "LC05BSEL" || u32(header, 8) != 1 ||
        u32(header, 12) > 256 || header.mid(80) != QByteArray(16, 0) ||
        header.mid(48, 32) != QByteArray::fromHex(sha256(code)))
        return -1;
    return int(u32(header, 12));
}
void BodySelectionImage::validate(const Rom &rom, const QByteArray &mappings) {
    const auto header = rom.bytes().mid(descriptorOffset, descriptorSize);
    if (const auto manifest = ShiftableManifest::read(rom);
        manifest && manifest->shiftedScopes.contains("ovl_10") &&
        header == QByteArray(descriptorSize, char(-1))) {
        if (mappings.isEmpty()) return;
        if (manifest->posePrivateCount.value_or(0) * 8 != mappings.size() ||
            manifest->poseMappingsSha256 != QByteArray::fromHex(sha256(mappings)))
            throw Error("Shifted private body selection manifest and animation mappings disagree");
        return;
    }
    LeaderSelectionImage::validate(rom, mappings);
    const int rows = count(rom);
    if (mappings.isEmpty() && !header.startsWith("LC05BSEL"))
        return;
    if (rows < 0 || rows * 8 != mappings.size() ||
        header.mid(16, 32) != QByteArray::fromHex(sha256(mappings)))
        throw Error("Private body selection code and its animation mappings disagree");
}
int LeaderSelectionImage::count(const Rom &rom) {
    const auto header = rom.bytes().mid(descriptorOffset, descriptorSize);
    if (header == QByteArray(descriptorSize, char(-1))) {
        if (const auto manifest = ShiftableManifest::read(rom);
            manifest && manifest->shiftedScopes.contains("ovl_10"))
            return manifest->posePrivateCount.value_or(0);
    }
    const auto code = rom.bytes().mid(offset, size);
    if (header == QByteArray(descriptorSize, char(-1)))
        return sha256(code) == "ebe111b4f7d06a5bd5fb95b23252a1b379445ce4961847a11076a1b62b11d48c"
                   ? 0
                   : -1;
    if (header.size() != descriptorSize || !header.startsWith("LC05LEAD") || u32(header, 8) != 1 ||
        u32(header, 12) > 256 || u32(header, 80) < BodySelectionImage::address ||
        u32(header, 80) >= BodySelectionImage::address + BodySelectionImage::size ||
        u32(header, 80) % 4 || header.mid(84) != QByteArray(12, 0) ||
        header.mid(48, 32) != QByteArray::fromHex(sha256(code)))
        return -1;
    return int(u32(header, 12));
}
void LeaderSelectionImage::validate(const Rom &rom, const QByteArray &mappings) {
    const auto header = rom.bytes().mid(descriptorOffset, descriptorSize);
    if (const auto manifest = ShiftableManifest::read(rom);
        manifest && manifest->shiftedScopes.contains("ovl_10") &&
        header == QByteArray(descriptorSize, char(-1))) {
        if (mappings.isEmpty()) return;
        if (manifest->posePrivateCount.value_or(0) * 8 != mappings.size() ||
            manifest->poseMappingsSha256 != QByteArray::fromHex(sha256(mappings)))
            throw Error("Shifted leader selection manifest and private pose mappings disagree");
        return;
    }
    // Earlier body-selection exports did not replace this routine; migrate on export.
    if (header == QByteArray(descriptorSize, char(-1)))
        return;
    const int rows = count(rom);
    if (rows < 0 || rows * 8 != mappings.size() ||
        header.mid(16, 32) != QByteArray::fromHex(sha256(mappings)))
        throw Error("Leader selection code and its private pose mappings disagree");
}
} // namespace lordly
