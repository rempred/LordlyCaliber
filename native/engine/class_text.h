#pragma once
#include "engine/resource.h"
#include <optional>
#include <QMap>

namespace lordly {
enum class ClassTextKind { Classes = 0, Items = 1, Consumables = 2 };

// ROM resource keys are relative to the game's resource header base, not RAM.
struct ClassTextPlacement {
    quint32 offset = 0, allocation = 0, decodedSize = 0, count = 0;
    ClassTextKind kind = ClassTextKind::Classes;
    bool items = false;
    bool waveA = false;
    static constexpr quint32 descriptorOffset = 0x2378854, descriptorSize = 64;
    static constexpr quint32 keyBase = 0x594280, retailKey = descriptorOffset - keyBase;
    static constexpr quint32 itemDescriptorOffset = 0x2374310;
    static constexpr quint32 consumableDescriptorOffset = 0x237744a;
    static quint32 descriptorOffsetFor(ClassTextKind kind) {
        return kind == ClassTextKind::Items        ? itemDescriptorOffset
               : kind == ClassTextKind::Consumables ? consumableDescriptorOffset
                                                    : descriptorOffset;
    }
    static std::optional<ClassTextPlacement> read(const Rom &rom, ClassTextKind kind);
    static std::optional<ClassTextPlacement> read(const Rom &rom, bool items = false) {
        return read(rom, items ? ClassTextKind::Items : ClassTextKind::Classes);
    }
    static QByteArray canonicalAll(const Rom &, QByteArray owner, qsizetype start);
    static QByteArray canonicalDescriptorReferences(const Rom &, QByteArray owner, qsizetype start);
    QByteArray canonicalReferences(const QByteArray &owner, qsizetype start) const;
};
// Compiled authored text is moved only when it outgrows the retail resource or
// already has an owned placement. Original help entries remain in the bank.
QByteArray linkClassText(const Rom &rom, const QByteArray &compiled, int count, ClassTextKind kind);
inline QByteArray linkClassText(const Rom &rom, const QByteArray &compiled, int count, bool items = false) {
    return linkClassText(rom, compiled, count, items ? ClassTextKind::Items : ClassTextKind::Classes);
}
inline constexpr quint32 classDescriptionReader = 0x801805d0;
void verifyClassDescriptionRouting(const QByteArray &image, quint32 entry);
void installClassDescriptionRouting(QByteArray &image, quint32 previousEntry,
                                    const QMap<quint32, QByteArray> &code);
} // namespace lordly
