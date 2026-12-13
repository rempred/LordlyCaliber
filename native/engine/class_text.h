#pragma once
#include "engine/resource.h"
#include <optional>
#include <QMap>

namespace lordly {
// ROM resource keys are relative to the game's resource header base, not RAM.
struct ClassTextPlacement {
    quint32 offset = 0, allocation = 0, decodedSize = 0, count = 0;
    bool items = false;
    static constexpr quint32 descriptorOffset = 0x2378854, descriptorSize = 64;
    static constexpr quint32 keyBase = 0x594280, retailKey = descriptorOffset - keyBase;
    static constexpr quint32 itemDescriptorOffset = 0x2374310;
    static std::optional<ClassTextPlacement> read(const Rom &rom, bool items = false);
    static QByteArray canonicalAll(const Rom &, QByteArray owner, qsizetype start);
    static QByteArray canonicalDescriptorReferences(const Rom &, QByteArray owner, qsizetype start);
    QByteArray canonicalReferences(const QByteArray &owner, qsizetype start) const;
};
// Compiled authored text is moved only when it outgrows the retail resource or
// already has an owned placement. Original help entries remain in the bank.
QByteArray linkClassText(const Rom &rom, const QByteArray &compiled, int count, bool items = false);
inline constexpr quint32 classDescriptionReader = 0x801805d0;
void verifyClassDescriptionRouting(const QByteArray &image, quint32 entry);
void installClassDescriptionRouting(QByteArray &image, quint32 previousEntry,
                                    const QMap<quint32, QByteArray> &code);
} // namespace lordly
