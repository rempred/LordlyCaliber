#pragma once
#include "engine/rom_writer.h"
#include <QByteArray>
#include <QJsonObject>
#include <QMap>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QtTypes>
#include <functional>

namespace lordly {
struct ShiftableOverride {
    QString unit; // Relative accepted library path.
    QByteArray source, expectedSourceSha256;
    QString forceScope; // May also be supplied without a unit.
};
struct ShiftableFeatureConstraints {
    QVector<ExportRange> fixedRomWrites;
    struct Binding {
        QString scope;
        quint32 vram = 0;
        quint32 bytes = 1;
    };
    QVector<Binding> fixedRamBindings;
    bool expandedArenaDirectory = false;
    bool allowOverflowArena = false;
    bool require4mbOverflow = false;
    quint32 arenaFloor = 0x80243DB0U;
    quint32 arenaCeiling = 0x80400000U;
    // Pure data-reference or retail-table ROM writes that may be superseded
    // by freshly compiled shiftable C code.
    QVector<ExportRange> supersedableFixedWrites;
    // Explicit user-authored fixed code-patch ROM ranges allowed to override
    // retail functions during selective overflow linking (Zero-Silent-Skip gate).
    QVector<ExportRange> userPatchRanges;
    struct ExternalSymbol {
        QString name;
        quint32 vram = 0;
        QString coexistWithScope; // Empty applies to all scopes; non-empty restricts to scopes coexisting with it.
    };
    QVector<ExternalSymbol> externalSymbols;
    // Relocated global symbols whose unedited shiftable callers must be discovered
    // and rebound in-place (in addition to binding edited/full-relink units).
    QVector<ExternalSymbol> rebindExternalSymbols;
    // Relative accepted-library header overrides (e.g. "include/game/battle_scene.h")
    // staged in place of the retail header during raw compilation.
    QMap<QString, QByteArray> headerOverrides;
};
using ShiftableProgressCallback = std::function<void(const QString &activity, int completed, int total)>;
struct LinkedScope {
    QString id, mode;
    int overlayId = -1;
    quint32 start = 0, reservationEnd = 0, romStart = 0, romEnd = 0;
    quint32 bssStart = 0, bssEnd = 0, textStart = 0, textEnd = 0, dataStart = 0, dataEnd = 0;
    QByteArray descriptor() const;
};
struct LinkedSymbol {
    QString scope, producer, name, binding, section, permissions;
    quint32 retailVram = 0, vram = 0, romOffset = 0, size = 0;
    QByteArray sha256;
};
struct LinkedOverflow {
    quint32 ramBase = 0, romStart = 0, romEnd = 0;
    quint32 bssBase = 0, bssBytes = 0;
    quint32 bootCaveRom = 0, bootHookRom = 0, chainedTarget = 0;
    QByteArray payloadSha256;
    quint32 arenaInitHookRom = 0;
};
struct LinkedLayout {
    QByteArray fingerprint, candidateSha256;
    QMap<QString, LinkedScope> scopes;
    QMap<QString, QByteArray> producerSha256;
    QVector<LinkedSymbol> symbols;
    QMap<quint32, quint32> relocationWords;
    LinkedOverflow overflow;
    bool expandedArenaDirectory = false;
    QJsonObject toJson() const;
    static LinkedLayout fromJson(const QJsonObject &json);
};
struct ShiftableLinkResult {
    struct Write { quint32 offset; QByteArray bytes; };
    QVector<Write> writes;
    QMap<int, QByteArray> updatedDescriptors;
    QMap<QString, quint32> relocatedToTail;
    QMap<QString, int> movedSymbolCounts;
    QStringList cascadedScopes;
    QStringList skippedWaveCSymbols;
    QVector<ExportRange> invalidatedRetailSpans;
    LinkedLayout layout;
    int cacheHits = 0, cacheMisses = 0;
};

// Throws Error on any failed readback, including bytes outside linker writes.
void validateShiftedRomImage(const QByteArray &image, const LinkedLayout &layout,
                             const QByteArray *precomputedImageSha = nullptr);

class ShiftableLinker {
  public:
    explicit ShiftableLinker(const QString &toolsRoot) : toolsRoot_(toolsRoot) {}
    // Call inside an ExportPlan action. Publish the candidate only after validation.
    ShiftableLinkResult link(const QByteArray &normalizedRetail, QByteArray &image,
                             const QVector<ShiftableOverride> &edits,
                             const ShiftableFeatureConstraints &constraints = {},
                             bool finalizeChecksum = true,
                             const ShiftableProgressCallback &progress = {},
                             bool validateOutput = true) const;
  private:
    QString toolsRoot_;
};
} // namespace lordly
