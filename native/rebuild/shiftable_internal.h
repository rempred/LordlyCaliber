#pragma once
#include "rebuild/shiftable_linker.h"
#include "rebuild/compiler.h"
#include "engine/rom.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QSet>
#include <QStringList>
#include <QTemporaryDir>
#include <QVector>
#include <QtTypes>

namespace lordly {
QByteArray splitAssemblyFunctions(const QByteArray &asmBytes);
}

namespace lordly::shift {
using Addresses = QMap<QString, quint32>;
constexpr quint32 maxRom = 0x04000000;
constexpr quint32 retailSize = 0x02800000;
constexpr quint32 overflowRamBase = 0x80600000U;
constexpr quint32 overflowCodeLimit = 0x80730000U;
constexpr quint32 overflowBssBase = 0x80730000U;
constexpr quint32 overflowBssLimit = 0x80740000U;
constexpr quint32 overflow4mbCeiling = 0x80400000U;
constexpr quint32 overflow4mbMinHeapHeadroom = 0x00150000U; // 1,344 KiB above permanentRamEnd
constexpr quint32 overflow4mbTiers[24] = {
    0x00004000U, 0x00008000U, 0x0000C000U, 0x00010000U,
    0x00014000U, 0x00018000U, 0x0001C000U, 0x00020000U,
    0x00024000U, 0x00028000U, 0x0002C000U, 0x00030000U,
    0x00034000U, 0x00038000U, 0x0003C000U, 0x00040000U,
    0x00044000U, 0x00048000U, 0x0004C000U, 0x00050000U,
    0x00054000U, 0x00058000U, 0x0005C000U, 0x00060000U}; // 16..384 KiB in 16 KiB steps (gated by 1,344 KiB heap floor)
constexpr quint32 overflow4mbArenaStubBytes = 0x40U; // 64-byte lc_arena_init_4mb trampoline
constexpr quint32 resourceArenaInitRom = 0x00001060U;
constexpr quint32 resourceArenaInitRam = 0x80070C60U;
constexpr quint32 overflowBootCaveRom = 0x00034F70U;
constexpr quint32 overflowBootCaveRam = 0x800A4B70U;
constexpr quint32 overflowBootCaveSize = 144U;
constexpr quint32 overflowBootHookRom = 0x000025A8U;
struct OverflowTierFull { QString unit; quint32 needed = 0; };
inline quint32 number(const QJsonValue &v) {
    const auto n = v.toInteger(-1);
    if (n < 0 || n > 0xffffffffLL) throw Error("Invalid unsigned catalog or layout field");
    return quint32(n);
}
inline quint32 aligned(quint64 value, quint32 alignment = 16) {
    if (!alignment || (alignment & (alignment - 1)) || value > 0x100000000ULL - alignment)
        throw Error("Invalid alignment or address overflow");
    return quint32((value + alignment - 1) & ~(quint64(alignment) - 1));
}
inline QString hex(quint32 n) { return "0x" + QString::number(n, 16); }
inline QSet<QString> names(const QJsonValue &v) {
    const auto list = v.toVariant().toStringList();
    return QSet<QString>(list.begin(), list.end());
}

struct Section {
    QString name;
    quint32 header = 0, index = 0, type = 0, flags = 0, offset = 0, size = 0, align = 0, address = 0;
};
struct Symbol {
    QString name, section;
    quint32 value = 0, size = 0, at = 0;
    int binding = 0, type = 0;
};
struct Relocation {
    QString section, target, symbol;
    quint32 offset = 0, type = 0;
};
struct InPlaceSlot {
    quint32 romStart = 0, vramStart = 0, bytes = 0, align = 1;
};
struct Elf {
    QByteArray bytes;
    QMap<QString, Section> sections;
    QVector<Symbol> symbols;
    QVector<Relocation> relocations;
    QSet<QString> defined, refs;
    explicit Elf(QByteArray data, bool linked = false, bool projected = false,
                 bool allowSplitText = false);
    QByteArray payload(const QString &name) const;
    bool fit(const QJsonObject &producer, const QMap<QString, InPlaceSlot> &unitSlots,
             const QSet<QString> &fixed = {},
             const QVector<QPair<quint32, quint32>> &pinnedVrams = {},
             bool allowRodataOverflow = false);
};
void truncateFunctionSectionForPreservedLive(QByteArray &elfBytes, const QString &secName);
struct Catalog {
    QMap<QString, QJsonObject> units, metadata;
    QMap<QString, QMap<QString, InPlaceSlot>> inPlaceSlots;
    QMap<QString, QStringList> byScope;
    QMap<QString, LinkedScope> retail;
    QVector<QStringList> groups;
    QVector<QPair<QString, QString>> overlayPairs, slabPairs;
    Addresses fallback;
    QMap<QString, QSet<QString>> reverseCallers;
    QMap<QString, QString> symbolOwners;
    QSet<QString> fixed, boundaries;
    QByteArray fingerprint, romSha256;
    Catalog();
    bool coexist(const QString &a, const QString &b) const;
    QString scopeForRom(quint32 romOffset) const;
};
const Catalog &catalog();
bool isRodataPartName(const QString &sec);
quint32 predecessorEnd(const LinkedScope &candidate, const QString &next);
void checkLayout(const QMap<QString, LinkedScope> &scopes, bool expanded);
void checkArena(const QVector<LinkedScope> &selection, quint32 base, bool expanded);
void checkFeatures(const ShiftableFeatureConstraints &features, const ShiftableLinkResult &result);
quint32 tailOffset(quint64 imageSize, quint64 bytes);
struct Output {
    LinkedScope scope;
    Addresses moved, imports;
    QVector<LinkedSymbol> symbols;
    QVector<LinkedSymbol> overflowSymbols;
    QMap<quint32, quint32> words; // Candidate VRAM, converted to ROM after allocation.
    QVector<ShiftableLinkResult::Write> writes;
    QByteArray payload;
    QStringList skippedWaveCSymbols;
};

class Build {
  public:
    Build(const QString &tools, const QByteArray &source, bool allowExportedSource = false);
    ShiftableLinkResult run(QByteArray &image, const QVector<ShiftableOverride> &edits,
                            const ShiftableFeatureConstraints &features, bool finalizeChecksum,
                            const ShiftableProgressCallback &progress = {});
  private:
    const Catalog &cat = catalog();
    QByteArray retail;
    const QByteArray *liveImage = nullptr;
    Compiler compiler;
    ShiftableProgressCallback progress;
    QVector<ShiftableFeatureConstraints::ExternalSymbol> externalSymbolOverrides;
    QVector<ShiftableFeatureConstraints::ExternalSymbol> rebindSymbolOverrides;
    QVector<ExportRange> supersedableRanges;
    QVector<ExportRange> fixedRomWriteRanges;
    QVector<ExportRange> userPatchRanges;
    QMap<QString, QByteArray> headerOverrides;
    bool allowOverflowArena = false;
    bool require4mbOverflow = false;
    bool expandedArenaDir = false;
    quint32 arenaFloor = 0x80243DB0U;
    quint32 active4mbCeiling = overflow4mbCeiling;
    QSet<QString> fixedRamPinnedScopes;
    QMap<QString, QVector<QPair<quint32, quint32>>> fixedRamPinnedRanges;
    QSet<QString> fixedRomPinnedScopes;
    bool overflowIn4mb = false;
    bool overflowUsed = false;
    quint32 activeOverflowRamBase = overflowRamBase;
    quint32 activeOverflowCodeLimit = overflowCodeLimit;
    quint32 activeOverflowBssBase = overflowBssBase;
    quint32 activeOverflowBssLimit = overflowBssLimit;
    quint32 overflowCodeCursor = overflowRamBase;
    quint32 overflowBssCursor = overflowBssBase;
    quint32 overflowBssFloor = overflow4mbCeiling;
    QMap<QString, QPair<quint32, quint32>> overflowCodeAllocs;
    QMap<QString, QPair<quint32, quint32>> overflowBssAllocs;
    QByteArray overflowCodePayload;
    QMap<QString, QByteArray> edits, raw, splitRaw, projected;
    QSet<QString> forced, dirty;
    QMap<QString, QSet<QString>> callers, refs;
    QMap<QString, QString> symbolProviders;
    QMap<QString, Output> outputs;
    QMap<QString, LinkedScope> placements;
    QMap<QString, QByteArray> producerHashes;

    Addresses waveCExternalForScope(const QString &scope) const;
    bool isSupersedableByte(qsizetype romPos) const;
    bool isFixedRomWriteByte(qsizetype romPos) const;
    bool isUserPatchRange(qsizetype romStart, quint32 bytes) const;
    bool isProtectedLiveByte(qsizetype romPos) const;
    bool isProtectedLiveRange(qsizetype romStart, quint32 bytes) const;
    bool hasLiveModifiedRange(qsizetype romStart, quint32 bytes) const;
    QByteArray composeInPlaceSymbolDigest(
        const LinkedScope &retailScope, const LinkedSymbol &sym, const QByteArray &linkedBytes,
        const QVector<ShiftableLinkResult::Write> &unitWrites, bool isProjectedCaller,
        const QVector<ExportRange> &activeRelocRanges = {},
        const QVector<ExportRange> &preservedRelocRanges = {}) const;
    QByteArray compile(const QString &unit, bool caller, QByteArray *splitOut = nullptr) const;
    void prepare(const QStringList &units, bool caller);
    QByteArray retained(const QString &scope, const QSet<QString> &defined,
                        bool includeBss = true) const;
    QByteArray strip(const QString &dir, const QString &inName = QStringLiteral("source.o"),
                     const QString &outName = QStringLiteral("clean.o")) const;
    Elf linkObjects(const QVector<QByteArray> &objects, const QString &script) const;
    void checkEdits();
    void checkMoved() const;
    void converge();
    bool tryLinkScopeInPlace(Output &out, const Addresses &movedExternal, bool useOverflow = false);
    quint32 retailSectionPhase(const QString &unit, const QString &secName, bool *hasRetail = nullptr) const;
    void verifyLinkedSectionAlignments(const QString &scopeId, const QString &unit, const Elf &input,
                                       const Elf &linked, const Addresses &secBase, bool edited) const;
    void verifyLinked64BitLoads(const QString &scopeId, const QString &unit, const Elf &input,
                                const Elf &linked, const Addresses &secBase) const;
    quint32 reserveOverflowCode(const QString &key, quint32 size, quint32 align, const QString &unit,
                                quint32 phase = 0U);
    quint32 reserveOverflowBss(const QString &key, quint32 size, quint32 align, const QString &unit,
                               quint32 phase = 0U);
    void linkScopeOverflowSelective(Output &out, const Addresses &movedExternal);
    void linkModScope(Output &out, const Addresses &external);
    void rebind(Output &out, const QString &unit, const Addresses &movedExternal,
                const Addresses &waveCExternal);
    void collect(Output &out, const Elf &input, const Elf &linked, const QString &unit,
                 const Addresses &base, bool rodataInOverflow = false);
    QString assignments(Output &out, const QSet<QString> &undefined, const Addresses &external,
                        const QJsonObject &bindings = {}) const;
};
} // namespace lordly::shift
