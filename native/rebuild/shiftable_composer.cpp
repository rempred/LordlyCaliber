#include "rebuild/shiftable_composer.h"
#include "rebuild/elf_linker.h"
#include "rebuild/shiftable_internal.h"
#include "rebuild/user_patches.h"
#include <QMap>
#include <QRegularExpression>
#include <algorithm>
#include <utility>

namespace lordly {
namespace {

// Accepted decomp TUs sometimes annotate `double`/`f64` constants with
// `__attribute__((aligned(4)))` (paired with a 4-byte lead-in pad) to byte-match
// retail `.rodata` sections that begin at `4 mod 8`. Once a TU is edited, any
// `4 mod 8` rodata insertion shifts those constants off 8-byte alignment and causes
// hardware `AdEL` faults on `ldc1`. Relaxing `aligned(4)` on edited TUs restores
// natural 8-byte KMC alignment (`sh_addralign = 8`), which ShiftableLinker honors.
void relaxAligned4Doubles(QByteArray &source) {
    if (!source.contains("aligned"))
        return;
    static const QRegularExpression reAfter(
        R"(\b((?:double|f64)\s+[A-Za-z_][A-Za-z0-9_]*(?:\s*\[[^\]]*\])?)\s*__attribute__\s*\(\s*\(\s*aligned\s*\(\s*4\s*\)\s*\)\s*\))");
    static const QRegularExpression reBefore(
        R"(__attribute__\s*\(\s*\(\s*aligned\s*\(\s*4\s*\)\s*\)\s*\)\s*((?:const\s+|static\s+)*(?:double|f64)\b))");
    QString text = QString::fromLatin1(source);
    const QString after1 = text.replace(reAfter, QStringLiteral("\\1"));
    QString after2 = after1;
    after2.replace(reBefore, QStringLiteral("\\1"));
    if (after2.size() != source.size())
        source = after2.toLatin1();
}

QString resolveCanonicalSymbol(const QJsonObject &producer, const QString &name) {
    if (name.isEmpty())
        return {};
    const auto bodies = producer["functionBodies"].toObject();
    if (bodies.contains(name))
        return name;
    const auto aliases = producer["aliases"].toObject();
    for (auto i = aliases.begin(); i != aliases.end(); ++i) {
        if (!i.key().compare(name, Qt::CaseInsensitive)) {
            const auto canonical = i->toObject()["symbol"].toString();
            if (bodies.contains(canonical))
                return canonical;
        }
    }
    for (auto i = bodies.begin(); i != bodies.end(); ++i) {
        if (!i.key().compare(name, Qt::CaseInsensitive))
            return i.key();
    }
    return name;
}

struct Segment {
    bool isFunction = false;
    QString symbol;
    QByteArray text;
    QStringList touchedBy;
    bool bodyReplaced = false;
    int highestLayer = -1;
};

void applyAnchoredEdits(QByteArray &buffer, const ShiftableSourceContribution &c,
                        const QStringList &priorIds) {
    if (c.transforms.isEmpty())
        throw Error("Empty AnchoredTransform contribution: " + c.sourceId);
    for (const auto &t : c.transforms) {
        if (t.anchor.isEmpty())
            throw Error("Empty anchor in shiftable contribution: " + c.sourceId);
        const auto first = buffer.indexOf(t.anchor);
        if (first < 0) {
            QString detail = QString("Shiftable anchor mismatch for %1 in %2 (%3)")
                                 .arg(c.sourceId, c.symbol.isEmpty() ? "<unit>" : c.symbol, c.unitPath);
            if (!priorIds.isEmpty())
                detail += "; prior edits: " + priorIds.join(", ");
            throw Error(detail);
        }
        if (t.allOccurrences) {
            buffer.replace(t.anchor, t.replacement);
        } else {
            if (buffer.indexOf(t.anchor, first + t.anchor.size()) >= 0)
                throw Error(QString("Ambiguous shiftable anchor for %1 in %2 (%3)")
                                .arg(c.sourceId, c.symbol.isEmpty() ? "<unit>" : c.symbol, c.unitPath));
            buffer.replace(first, t.anchor.size(), t.replacement);
        }
    }
}

} // namespace

void ShiftableComposer::add(ShiftableSourceContribution contribution) {
    if (contribution.sourceId.isEmpty())
        throw Error("Shiftable contribution requires a non-empty sourceId");
    const auto &cat = shift::catalog();
    if (!contribution.forceScope.isEmpty() && contribution.unitPath.isEmpty()) {
        if (!cat.metadata.value(contribution.forceScope)["shiftable"].toBool())
            throw Error("Shiftable forceScope is fixed or unknown: " + contribution.forceScope);
        contributions_.append(std::move(contribution));
        return;
    }
    const auto producer = cat.units.value(contribution.unitPath);
    if (producer.isEmpty())
        throw Error("Unknown shiftable library unit: " + contribution.unitPath);
    const auto scope = producer["scope"].toString();
    if (!cat.metadata.value(scope)["shiftable"].toBool())
        throw Error("Unit belongs to a fixed non-shiftable scope: " + contribution.unitPath + " (" + scope + ")");
    if (!contribution.symbol.isEmpty())
        contribution.symbol = resolveCanonicalSymbol(producer, contribution.symbol);
    contributions_.append(std::move(contribution));
}

void ShiftableComposer::addUserPatches(const QJsonArray &patches) {
    static const QSet<QString> allowed{"id", "language", "source", "unit", "owner", "shiftable",
                                       "expectedSourceSha256", "enabled"};
    for (const auto &v : patches) {
        const auto p = v.toObject();
        if (!isShiftablePatch(p))
            continue;
        for (const auto &key : p.keys())
            if (!allowed.contains(key))
                throw Error("Unsupported shiftable patch field " + key);
        const auto target = shiftableTarget(p);
        const auto producer = shift::catalog().units.value(target.unit);
        const auto digest = producer["sourceSha256"].toString().toLower().toLatin1();
        const auto original = readBuildFile(":/game/accepted/library/" + target.unit);
        const auto trimmed = p["source"].toString().trimmed().toUtf8();
        if (p["language"] != "c" || trimmed.isEmpty() || trimmed.contains('\0'))
            throw Error("A shiftable patch requires C source");
        if (sha256(original) != digest ||
            p["expectedSourceSha256"].toString().toLower().toLatin1() != digest)
            throw Error("Missing or mismatched expectedSourceSha256 for " + target.unit);
        if (!p["enabled"].toBool(true))
            continue;
        ShiftableSourceContribution c;
        c.sourceId = "user:" + p["id"].toString();
        c.unitPath = target.unit;
        c.symbol = target.symbol;
        c.layer = ShiftableSourceContribution::Layer::UserPatch;
        c.expectedSourceSha256 = digest;
        if (target.symbol.isEmpty()) {
            c.kind = ShiftableSourceContribution::Kind::WholeUnit;
            c.replacement = p["source"].toString().toUtf8();
        } else {
            c.kind = ShiftableSourceContribution::Kind::BodyReplace;
            c.replacement = trimmed;
        }
        add(std::move(c));
    }
}

QSet<QString> ShiftableComposer::touchedUnits() const {
    QSet<QString> result;
    for (const auto &c : contributions_)
        if (!c.unitPath.isEmpty())
            result.insert(c.unitPath);
    return result;
}

QSet<QString> ShiftableComposer::touchedScopes() const {
    const auto &cat = shift::catalog();
    QSet<QString> result;
    for (const auto &c : contributions_) {
        if (!c.forceScope.isEmpty())
            result.insert(c.forceScope);
        if (!c.unitPath.isEmpty()) {
            const auto scope = cat.units.value(c.unitPath)["scope"].toString();
            if (!scope.isEmpty())
                result.insert(scope);
        }
    }
    return result;
}

bool ShiftableComposer::touchesScope(const QString &scope) const {
    return touchedScopes().contains(scope);
}

bool ShiftableComposer::touchesUnit(const QString &unitPath) const {
    for (const auto &c : contributions_)
        if (c.unitPath == unitPath)
            return true;
    return false;
}

bool ShiftableComposer::touchesFunction(const QString &unitPath, const QString &symbol) const {
    const auto producer = shift::catalog().units.value(unitPath);
    const auto canonical = resolveCanonicalSymbol(producer, symbol);
    for (const auto &c : contributions_) {
        if (c.unitPath != unitPath)
            continue;
        if (c.kind == ShiftableSourceContribution::Kind::WholeUnit)
            return true;
        if (c.symbol == canonical)
            return true;
    }
    return false;
}

QVector<ExportRange> ShiftableComposer::ownedRetailFunctionRanges() const {
    const auto &cat = shift::catalog();
    QVector<ExportRange> ranges;
    QMap<QString, QSet<QString>> funcsByUnit;
    QSet<QString> wholeUnits;
    for (const auto &c : contributions_) {
        if (c.unitPath.isEmpty())
            continue;
        if (c.symbol.isEmpty()) {
            if (c.kind == ShiftableSourceContribution::Kind::WholeUnit)
                wholeUnits.insert(c.unitPath);
        } else {
            funcsByUnit[c.unitPath].insert(c.symbol);
        }
    }
    for (const auto &unit : wholeUnits) {
        const auto p = cat.units.value(unit);
        const auto textSlot = p["slots"].toObject()[".text"].toObject();
        if (textSlot.isEmpty())
            continue;
        const auto start = qsizetype(shift::number(textSlot["romStart"]));
        const auto bytes = qsizetype(shift::number(textSlot["bytes"]));
        if (bytes > 0)
            ranges.append({start, start + bytes});
    }
    for (auto it = funcsByUnit.cbegin(); it != funcsByUnit.cend(); ++it) {
        if (wholeUnits.contains(it.key()))
            continue;
        const auto p = cat.units.value(it.key());
        const auto textSlot = p["slots"].toObject()[".text"].toObject();
        if (textSlot.isEmpty())
            continue;
        const auto textRom = qsizetype(shift::number(textSlot["romStart"]));
        for (const auto &symVal : p["symbols"].toArray()) {
            const auto sym = symVal.toObject();
            if (sym["section"].toString() != ".text")
                continue;
            const auto name = sym["name"].toString();
            if (!it.value().contains(name))
                continue;
            const auto off = qsizetype(shift::number(sym["offset"]));
            const auto sz = qsizetype(shift::number(sym["size"]));
            if (sz > 0)
                ranges.append({textRom + off, textRom + off + sz});
        }
    }
    std::sort(ranges.begin(), ranges.end(),
              [](ExportRange a, ExportRange b) { return a.begin == b.begin ? a.end < b.end : a.begin < b.begin; });
    return ranges;
}

QVector<ShiftableOverride> ShiftableComposer::compose() const {
    const auto &cat = shift::catalog();
    QMap<QString, QVector<ShiftableSourceContribution>> byUnit;
    QSet<QString> forcedScopes;
    for (const auto &c : contributions_) {
        if (!c.forceScope.isEmpty() && c.unitPath.isEmpty()) {
            forcedScopes.insert(c.forceScope);
        } else {
            byUnit[c.unitPath].append(c);
            if (!c.forceScope.isEmpty())
                forcedScopes.insert(c.forceScope);
        }
    }

    QVector<ShiftableOverride> overrides;
    for (auto it = byUnit.begin(); it != byUnit.end(); ++it) {
        const QString &unitPath = it.key();
        auto &list = it.value();
        const auto producer = cat.units.value(unitPath);
        const auto digest = producer["sourceSha256"].toString().toLower().toLatin1();
        const auto original = readBuildFile(":/game/accepted/library/" + unitPath);
        if (sha256(original) != digest)
            throw Error("Authenticated library source mismatch for " + unitPath);

        // Deterministic ordering: Layer (Bugfix < BuiltinFeature < UserPatch), then Kind, then sourceId.
        std::sort(list.begin(), list.end(), [](const ShiftableSourceContribution &a, const ShiftableSourceContribution &b) {
            if (int(a.layer) != int(b.layer))
                return int(a.layer) < int(b.layer);
            if (int(a.kind) != int(b.kind))
                return int(a.kind) < int(b.kind);
            return a.sourceId < b.sourceId;
        });

        // Validate WholeUnit conflict policy (fail closed unless allowClobberLowerLayers).
        int wholeIdx = -1;
        for (int i = 0; i < list.size(); ++i) {
            if (!list[i].expectedSourceSha256.isEmpty() &&
                list[i].expectedSourceSha256.toLower() != digest)
                throw Error("Stale expectedSourceSha256 for " + list[i].sourceId + " on " + unitPath);
            if (list[i].kind == ShiftableSourceContribution::Kind::WholeUnit) {
                if (wholeIdx >= 0)
                    throw Error("Duplicate WholeUnit shiftable override in " + unitPath + ": " +
                                list[wholeIdx].sourceId + " vs " + list[i].sourceId);
                wholeIdx = i;
            }
        }
        if (wholeIdx >= 0) {
            if (list.size() > 1) {
                QStringList others;
                for (int i = 0; i < list.size(); ++i)
                    if (i != wholeIdx)
                        others << list[i].sourceId;
                if (!list[wholeIdx].allowClobberLowerLayers || wholeIdx != list.size() - 1)
                    throw Error("Shiftable WholeUnit conflict in " + unitPath + ": " +
                                list[wholeIdx].sourceId + " conflicts with " + others.join(", "));
            }
            const auto &w = list[wholeIdx];
            if (w.replacement.isEmpty() || w.replacement.contains('\0'))
                throw Error("Invalid WholeUnit C source in " + w.sourceId);
            QByteArray wholeSource = w.replacement;
            relaxAligned4Doubles(wholeSource);
            overrides.append({unitPath, wholeSource, digest, w.forceScope});
            continue;
        }

        // Pre-slice immutable retail function bodies FIRST so edits never shift offsets.
        struct RetailSpan {
            QString symbol;
            qsizetype start;
            qsizetype end;
        };
        QVector<RetailSpan> spans;
        const auto bodies = producer["functionBodies"].toObject();
        for (auto b = bodies.begin(); b != bodies.end(); ++b) {
            const auto obj = b->toObject();
            const auto s = qsizetype(shift::number(obj["start"]));
            const auto e = qsizetype(shift::number(obj["endExclusive"]));
            if (s < e && e <= original.size() && original[s] == '{' && original[e - 1] == '}' &&
                sha256(original.mid(s, e - s)) == obj["sha256"].toString().toLower().toLatin1())
                spans.append({b.key(), s, e});
        }
        std::sort(spans.begin(), spans.end(),
                  [](const RetailSpan &a, const RetailSpan &b) { return a.start < b.start; });

        QVector<Segment> segments;
        QMap<QString, int> funcSegIndex;
        qsizetype cursor = 0;
        for (const auto &sp : std::as_const(spans)) {
            if (sp.start < cursor)
                continue;
            if (sp.start > cursor)
                segments.append({false, {}, original.mid(cursor, sp.start - cursor), {}, false, -1});
            funcSegIndex.insert(sp.symbol, int(segments.size()));
            segments.append({true, sp.symbol, original.mid(sp.start, sp.end - sp.start), {}, false, -1});
            cursor = sp.end;
        }
        if (cursor < original.size())
            segments.append({false, {}, original.mid(cursor), {}, false, -1});

        QByteArray appendix;
        QString unitForceScope;
        for (const auto &c : std::as_const(list)) {
            if (!c.forceScope.isEmpty())
                unitForceScope = c.forceScope;
            if (c.kind == ShiftableSourceContribution::Kind::UnitAppendix) {
                if (c.replacement.contains('\0'))
                    throw Error("Invalid NUL byte in UnitAppendix: " + c.sourceId);
                appendix += "\n/* --- " + c.sourceId.toUtf8() + " --- */\n" + c.replacement + "\n";
                continue;
            }
            if (c.kind == ShiftableSourceContribution::Kind::BodyReplace) {
                if (c.symbol.isEmpty() || !funcSegIndex.contains(c.symbol))
                    throw Error("Unknown authenticated function body " + c.symbol + " in " + unitPath +
                                " (requested by " + c.sourceId + ")");
                auto &seg = segments[funcSegIndex.value(c.symbol)];
                if (!seg.touchedBy.isEmpty() && !c.allowClobberLowerLayers) {
                    throw Error(QString("Shiftable function conflict in %1 (%2): %3 conflicts with %4")
                                    .arg(c.symbol, unitPath, seg.touchedBy.join(", "), c.sourceId));
                }
                if (c.replacement.isEmpty() || c.replacement.contains('\0'))
                    throw Error("Invalid BodyReplace source in " + c.sourceId);
                seg.text = c.replacement;
                seg.bodyReplaced = true;
                seg.touchedBy.append(c.sourceId);
                seg.highestLayer = std::max(seg.highestLayer, int(c.layer));
                continue;
            }
            // AnchoredTransform
            if (!c.symbol.isEmpty()) {
                if (!funcSegIndex.contains(c.symbol))
                    throw Error("Unknown authenticated function body " + c.symbol + " in " + unitPath +
                                " (requested by " + c.sourceId + ")");
                auto &seg = segments[funcSegIndex.value(c.symbol)];
                applyAnchoredEdits(seg.text, c, seg.touchedBy);
                seg.touchedBy.append(c.sourceId);
                seg.highestLayer = std::max(seg.highestLayer, int(c.layer));
            } else {
                // TU-level AnchoredTransform (e.g., static data tables, file-scope constants, or prototypes)
                // Search non-function segments first; if none match, allow matching a unique untouched function segment.
                for (const auto &t : c.transforms) {
                    if (t.anchor.isEmpty())
                        throw Error("Empty anchor in TU-level shiftable contribution: " + c.sourceId);
                    QVector<int> matches;
                    for (int si = 0; si < segments.size(); ++si) {
                        if (!segments[si].isFunction && segments[si].text.contains(t.anchor))
                            matches.append(si);
                    }
                    if (matches.isEmpty()) {
                        for (int si = 0; si < segments.size(); ++si)
                            if (segments[si].isFunction && segments[si].text.contains(t.anchor))
                                matches.append(si);
                    }
                    if (matches.isEmpty())
                        throw Error(QString("Shiftable TU-level anchor mismatch for %1 in %2")
                                        .arg(c.sourceId, unitPath));
                    if (!t.allOccurrences && matches.size() > 1)
                        throw Error(QString("Ambiguous TU-level shiftable anchor for %1 in %2")
                                        .arg(c.sourceId, unitPath));
                    for (int si : matches) {
                        auto &seg = segments[si];
                        const auto first = seg.text.indexOf(t.anchor);
                        if (!t.allOccurrences && seg.text.indexOf(t.anchor, first + t.anchor.size()) >= 0)
                            throw Error(QString("Ambiguous TU-level shiftable anchor for %1 in %2")
                                            .arg(c.sourceId, unitPath));
                        if (t.allOccurrences)
                            seg.text.replace(t.anchor, t.replacement);
                        else
                            seg.text.replace(first, t.anchor.size(), t.replacement);
                        seg.touchedBy.append(c.sourceId);
                        seg.highestLayer = std::max(seg.highestLayer, int(c.layer));
                    }
                }
            }
        }

        QByteArray composed;
        composed.reserve(original.size() + appendix.size() + 256);
        for (const auto &seg : std::as_const(segments))
            composed += seg.text;
        composed += appendix;
        relaxAligned4Doubles(composed);
        overrides.append({unitPath, composed, digest, unitForceScope});
    }

    for (const auto &scope : std::as_const(forcedScopes)) {
        bool alreadyCovered = false;
        for (const auto &ov : std::as_const(overrides)) {
            if (ov.forceScope == scope || cat.units.value(ov.unit)["scope"].toString() == scope) {
                alreadyCovered = true;
                break;
            }
        }
        if (!alreadyCovered)
            overrides.append({{}, {}, {}, scope});
    }
    return overrides;
}

} // namespace lordly
