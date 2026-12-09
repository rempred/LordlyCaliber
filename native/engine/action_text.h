#pragma once
#include "engine/resource.h"
#include <optional>

namespace lordly {
// Action help descriptions (bank 15, retail 159 entries) can outgrow their
// retail LZSS slot or expand up to 255 entries for custom attacks (159..254).
struct ActionTextPlacement {
    quint32 offset = 0, allocation = 0, decodedSize = 0, count = 0;
    static constexpr quint32 descriptorOffset = 0x237aa42, descriptorSize = 64;
    static constexpr quint32 keyBase = 0x594280, retailKey = descriptorOffset - keyBase;
    static constexpr quint32 funcOwnerOffset = 0x55b28, funcOwnerSize = 2444;
    static constexpr quint32 directoryOwnerOffset = 0x66d4c, directoryOwnerSize = 84;
    static constexpr quint32 directoryWord = 0x66d88;
    static constexpr int retailCount = 159, maximumCount = 255;
    static std::optional<ActionTextPlacement> read(const Rom &rom);
    static QByteArray canonicalReferences(const Rom &rom, QByteArray bytes, qsizetype start);
};
QByteArray linkActionText(const Rom &rom, const QByteArray &compiled, int count);
} // namespace lordly
