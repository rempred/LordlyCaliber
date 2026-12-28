#include "rebuild/pose_runtime.h"
#include "rebuild/accepted_rom.h"

namespace lordly {
namespace {
constexpr int heightOffset = 0x20d590, heightSize = 196;
constexpr auto heightEntry = "fa4624c6c2578fbb6827660bf2970f035f65943b4e19456286e89f70a6257346";
} // namespace

// Legacy v0.7/v0.8 LCHGHT01 detector used solely to restore retail bytes before Wave A upgrade.
quint32 poseHeightRuntimeAddress(const Rom &rom, const std::optional<ClassPlacement> &placement) {
    if (!placement) return 0;
    const auto function = rom.bytes().mid(heightOffset, heightSize);
    if (sha256(function.left(64)) != heightEntry ||
        function.mid(68) != acceptedRomBytes(heightOffset + 68, heightSize - 68)) return 0;
    const quint32 address = u32(function, 64);
    const auto &layout = placement->layout;
    if (address % 16 || address < layout.discovery + 32 + poseHeightHeaderSize || address >= layout.end)
        return 0;
    const auto at = placement->dataRomOffset + address - layout.indexBase - poseHeightHeaderSize;
    const auto header = rom.bytes().mid(at, poseHeightHeaderSize);
    if (!header.startsWith("LCHGHT01") || u32(header, 8) != address || !u32(header, 12) ||
        u32(header, 12) % 16 || quint64(address) + u32(header, 12) > layout.end)
        return 0;
    return address;
}
} // namespace lordly
