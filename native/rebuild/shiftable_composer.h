#pragma once
#include "rebuild/shiftable_linker.h"
#include <QByteArray>
#include <QJsonArray>
#include <QSet>
#include <QString>
#include <QVector>

namespace lordly {

struct ShiftableAnchoredEdit {
    QByteArray anchor;
    QByteArray replacement;
    bool allOccurrences = false;
};

struct ShiftableSourceContribution {
    enum class Layer { Bugfix = 0, BuiltinFeature = 1, UserPatch = 2 };
    enum class Kind { AnchoredTransform, BodyReplace, UnitAppendix, WholeUnit };

    QString sourceId;
    QString unitPath;
    QString symbol; // Empty for UnitAppendix, WholeUnit, or TU-level AnchoredTransform
    Layer layer = Layer::BuiltinFeature;
    Kind kind = Kind::AnchoredTransform;
    QByteArray replacement;
    QVector<ShiftableAnchoredEdit> transforms;
    QString forceScope;
    QByteArray expectedSourceSha256;
    bool allowClobberLowerLayers = false;
};

// Pre-link C source composition across Bugfix (Layer 0), Built-in Features (Layer 1),
// and User Shiftable Patches (Layer 2). Pre-slices retail function bodies before any
// mutation so offsets never shift across layers, and fails closed on conflicts.
class ShiftableComposer {
  public:
    void add(ShiftableSourceContribution contribution);
    void addUserPatches(const QJsonArray &patches);

    bool empty() const { return contributions_.isEmpty(); }
    const QVector<ShiftableSourceContribution> &contributions() const { return contributions_; }

    QSet<QString> touchedUnits() const;
    QSet<QString> touchedScopes() const;
    bool touchesScope(const QString &scope) const;
    bool touchesUnit(const QString &unitPath) const;
    bool touchesFunction(const QString &unitPath, const QString &symbol) const;

    // Retail ROM ranges owned by contributed functions/units (for Wave C skip coordination).
    QVector<ExportRange> ownedRetailFunctionRanges() const;

    // Resolve all layers deterministically into ShiftableOverride inputs for ShiftableLinker.
    QVector<ShiftableOverride> compose() const;

  private:
    QVector<ShiftableSourceContribution> contributions_;
};

} // namespace lordly
