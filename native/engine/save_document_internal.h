#pragma once
#include "engine/save_document.h"
#include "game/classes/save_format.h"
#include <utility>

namespace lordly::save_detail {
inline constexpr int roster = 0x193bc0;
inline constexpr int stride = 56;
// Virtual offset inside decoded 4 MiB RAM for battery/Pak bag slots 40..253
// (214 * 4 = 856 bytes) and expanded equipment slots 278..509 (232 * 4 = 928 bytes),
// safely disjoint from retail BSS and player roster.
inline constexpr int extraBagOffset = 0x3f8000;
inline constexpr int extraEquipOffset = 0x3f9000;
inline const QByteArray rzipMagic = QByteArray::fromHex("23525a4950760123");

inline void bagPutBits(QByteArray &buf, int base, int bit, int count, quint32 value) {
    for (int i = 0; i < count; ++i) {
        const int pos = bit + i;
        if ((value >> i) & 1U) {
            const int at = base + (pos >> 3);
            put8(buf, at, quint8(u8(buf, at) | (1U << (pos & 7))));
        }
    }
}

inline quint32 bagGetBits(const QByteArray &buf, int base, int bit, int count) {
    quint32 out = 0;
    for (int i = 0; i < count; ++i) {
        const int pos = bit + i;
        if ((u8(buf, base + (pos >> 3)) >> (pos & 7)) & 1U)
            out |= (1U << i);
    }
    return out;
}

inline QByteArray swapWords(QByteArray bytes) {
    if (bytes.size() % 4)
        throw Error("Word-swapped save length is not aligned");
    for (qsizetype i = 0; i < bytes.size(); i += 4) {
        std::swap(bytes[i], bytes[i + 3]);
        std::swap(bytes[i + 1], bytes[i + 2]);
    }
    return bytes;
}

inline quint32 number(const QByteArray &bytes, int at, int count) {
    quint32 result = 0;
    for (int i = 0; i < count; ++i)
        result = (result << 8) | u8(bytes, at + i);
    return result;
}

inline void writeNumber(QByteArray &bytes, int at, int count, quint32 value) {
    for (int i = count - 1; i >= 0; --i) {
        put8(bytes, at + i, quint8(value));
        value >>= 8;
    }
}

inline bool rosterPresent(const QByteArray &ram) {
    const int first = roster + stride;
    return ram.size() >= 0x200000 && u8(ram, first + 17) && u8(ram, first + 19) >= 1 &&
           u8(ram, first + 19) <= 99;
}

inline QString decodeSaveName(const QByteArray &ram, int at, bool packed) {
    QString result;
    for (int i = 0; i < (packed ? 13 : 17); ++i) {
        const auto byte = u8(ram, at + i);
        if (byte == (packed ? 255 : 0))
            break;
        const int character = packed ? byte - 16 : byte;
        if (character >= 32 && character < 127)
            result += QChar(character);
        else
            result += QString("{%1}").arg(byte, 2, 16, QChar('0'));
    }
    return result;
}

inline int recordOffset(int slot, int expanded) {
    return int(lc_save_record_offset(unsigned(slot), unsigned(expanded)));
}
} // namespace lordly::save_detail
