#include "rebuild/user_patches.h"
#include "rebuild/shiftable_internal.h"
#include "rebuild/elf_linker.h"
#include <algorithm>

namespace lordly {
bool isShiftablePatch(const QJsonObject &patch) {
    return patch.contains("unit") || patch["shiftable"].toBool();
}

bool hasEnabledShiftablePatches(const QJsonArray &patches) {
    for (const auto &v : patches)
        if (v.toObject()["enabled"].toBool(true) && isShiftablePatch(v.toObject()))
            return true;
    return false;
}

ShiftableTarget shiftableTarget(const QJsonObject &patch) {
    const auto &cat = shift::catalog();
    if (patch.contains("unit")) {
        const auto unit = patch["unit"].toString();
        const auto scope = cat.units.value(unit)["scope"].toString();
        if (patch.contains("owner") || patch.contains("shiftable") ||
            !cat.metadata.value(scope)["shiftable"].toBool())
            throw Error("Specify a movable KMC unit without owner or shiftable: " + unit);
        return {unit, scope, {}};
    }
    const auto name = patch["owner"].toString();
    ShiftableTarget match;
    for (const auto &p : cat.units) {
        const auto bodies = p["functionBodies"].toObject();
        const auto aliases = p["aliases"].toObject();
        auto canonical = name;
        for (auto i = aliases.begin(); i != aliases.end(); ++i)
            if (!i.key().compare(name, Qt::CaseInsensitive)) {
                canonical = i->toObject()["symbol"].toString();
                break;
            }
        for (auto i = bodies.begin(); i != bodies.end(); ++i) {
            if (i.key().compare(canonical, Qt::CaseInsensitive)) continue;
            if (!match.unit.isEmpty()) throw Error("Ambiguous shiftable function " + name);
            match = {p["source"].toString(), p["scope"].toString(), i.key()};
        }
    }
    if (name.isEmpty() || !cat.metadata.value(match.scope)["shiftable"].toBool())
        throw Error("No authenticated single-definition function body for " + name);
    return match;
}

QVector<ShiftableOverride> shiftableOverrides(const QJsonArray &patches) {
    struct Body {
        qsizetype start, end;
        QByteArray source;
    };
    struct Edits {
        ShiftableOverride change;
        QVector<Body> bodies;
        bool whole = false;
    };
    QMap<QString, Edits> units;
    for (const auto &v : patches) {
        const auto p = v.toObject();
        if (!isShiftablePatch(p)) continue;
        static const QSet<QString> allowed{"id", "language", "source", "unit", "owner", "shiftable",
                                           "expectedSourceSha256", "enabled"};
        for (const auto &key : p.keys())
            if (!allowed.contains(key)) throw Error("Unsupported shiftable patch field " + key);
        const auto target = shiftableTarget(p);
        const auto producer = shift::catalog().units.value(target.unit);
        const auto digest = producer["sourceSha256"].toString().toLower().toLatin1();
        const auto original = readBuildFile(":/game/accepted/library/" + target.unit);
        const auto source = p["source"].toString().trimmed().toUtf8();
        if (p["language"] != "c" || source.isEmpty() || source.contains('\0'))
            throw Error("A shiftable patch requires C source");
        if (sha256(original) != digest || p["expectedSourceSha256"].toString().toLower().toLatin1() != digest)
            throw Error("Missing or mismatched expectedSourceSha256 for " + target.unit);
        if (!p["enabled"].toBool(true)) continue;
        auto &edits = units[target.unit];
        if (edits.whole || (target.symbol.isEmpty() && !edits.bodies.isEmpty()))
            throw Error("Mixed or duplicate shiftable unit overrides for " + target.unit);
        if (target.symbol.isEmpty()) {
            edits.whole = true;
            edits.change = {target.unit, p["source"].toString().toUtf8(), digest, {}};
            continue;
        }
        const auto span = producer["functionBodies"].toObject()[target.symbol].toObject();
        const auto start = shift::number(span["start"]), end = shift::number(span["endExclusive"]);
        if (start >= end || end > original.size() || original[start] != '{' || original[end - 1] != '}' ||
            sha256(original.mid(start, end - start)) != span["sha256"].toString().toLower().toLatin1())
            throw Error("Invalid authenticated body span for " + target.symbol);
        edits.change = {target.unit, original, digest, {}};
        edits.bodies.append({start, end, source});
    }
    QVector<ShiftableOverride> result;
    for (auto &edits : units) {
        std::sort(edits.bodies.begin(), edits.bodies.end(),
                  [](const Body &a, const Body &b) { return a.start > b.start; });
        auto limit = edits.change.source.size();
        for (const auto &body : std::as_const(edits.bodies)) {
            if (body.end > limit)
                throw Error("Duplicate or overlapping shiftable body override in " + edits.change.unit);
            edits.change.source.replace(body.start, body.end - body.start, body.source);
            limit = body.start;
        }
        result.append(std::move(edits.change));
    }
    return result;
}
} // namespace lordly
