#pragma once
#include "rebuild/shiftable_internal.h"
#include <optional>

namespace lordly::shift {

struct RetainedElfSymbol {
    QString name;
    bool isBss = false;
    quint32 offset = 0;
};

// Synthesize an ELF32 big-endian relocatable .o identical in section payloads,
// 16-byte alignment, and global @object exports to `mips-kmc-elf-as.exe -force-n64align`
// + `strip()`, without spawning external processes.
QByteArray synthesizeRetainedElf(const QByteArray &dataBytes, quint32 bssBytes,
                                 const QVector<RetainedElfSymbol> &symbols);

// Synthesize a minimal SHT_NOBITS .bss spacer ELF32 big-endian .o (align 1) for linkModScope.
QByteArray synthesizeBssSpacerElf(quint32 bytes);

// Fast in-process MIPS ELF32 REL linker supporting the exact script subset emitted
// by Build::rebind, tryLinkScopeInPlace, linkScopeOverflowSelective, and linkModScope.
// Returns std::nullopt on any unsupported construct so callers seamlessly fall back
// to mips-kmc-elf-ld.exe.
std::optional<Elf> tryLinkObjectsInProcess(const QVector<QByteArray> &objects,
                                           const QString &script);

// Compare an in-process linked Elf against a GNU ld reference Elf (used when
// LORDLY_VERIFY_INPROCESS_LINKER=1). Throws Error on any discrepancy.
void verifyInProcessLinkParity(const Elf &inProc, const Elf &refLd, const QString &context);

} // namespace lordly::shift
