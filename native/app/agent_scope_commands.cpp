#include "app/agent_operations.h"
#include "app/agent_schema.h"
#include "rebuild/shiftable_internal.h"
#include "rebuild/user_patches.h"
#include <QTemporaryDir>
#include <algorithm>

namespace lordly {
namespace {
ShiftableFeatureConstraints constraints(AgentExecutionContext &ctx) {
    // Query the same feature builders without requiring pending shifts to link successfully.
    auto project = ctx.project;
    QJsonArray builtIns;
    for (const auto &v : project.codePatches()) {
        const auto patch = v.toObject();
        if (patch.contains("module") || isExpansionPakPatch(patch)) builtIns.append(v);
    }
    project.setCodePatches(builtIns);
    QTemporaryDir dir;
    if (!dir.isValid()) throw Error("Cannot stage scope inspection");
    ShiftableFeatureConstraints features;
    rebuild(project, ctx.tools, dir.path(), {}, nullptr, nullptr, &features);
    features.fixedRomWrites += enabledUserPatchRanges(ctx.project.codePatches());
    return features;
}

QJsonArray conflicts(const LinkedScope &s, const ShiftableFeatureConstraints &features) {
    QStringList out;
    for (const auto &range : features.fixedRomWrites) {
        const auto descriptor = 0x387c0 + s.overlayId * 40;
        if ((range.begin < s.romEnd && range.end > s.romStart) ||
            (s.overlayId >= 0 && range.begin < descriptor + 40 && range.end > descriptor))
            out << "ROM " + shift::hex(quint32(range.begin)) + ".." + shift::hex(quint32(range.end));
    }
    for (const auto &binding : features.fixedRamBindings)
        if (binding.scope == s.id) out << "RAM " + shift::hex(binding.vram);
    out.removeDuplicates();
    out.sort();
    return QJsonArray::fromStringList(out);
}

QJsonValue scopes(AgentExecutionContext &ctx, const QJsonObject &o) {
    const auto &cat = shift::catalog();
    const auto features = constraints(ctx);
    QJsonArray rows;
    for (const auto &s : cat.retail) {
        const auto m = cat.metadata.value(s.id);
        const auto units = cat.byScope.value(s.id);
        if ((o.contains("scope") && o["scope"] != s.id) ||
            (o.contains("overlayId") && o["overlayId"].toInt() != s.overlayId) ||
            (o["shiftableOnly"].toBool() && !m["shiftable"].toBool()) ||
            (o.contains("producer") && !units.contains(o["producer"].toString())))
            continue;
        auto next = [&](const auto &pairs, quint32 ceiling = 0) -> QJsonValue {
            for (const auto &[a,b] : pairs) {
                if (a != s.id) continue;
                const auto start = cat.retail.value(b).start;
                if (!ceiling || start < ceiling) ceiling = start;
            }
            return ceiling ? QJsonValue(qint64(ceiling)) : QJsonValue();
        };
        QSet<QString> fixed;
        QJsonArray producers;
        for (const auto &unit : units) {
            const auto p = cat.units.value(unit);
            const auto names = shift::names(p["definedGlobals"]);
            for (const auto &name : names)
                if (cat.fixed.contains(name)) fixed.insert(name);
            for (const auto &name : p["aliases"].toObject().keys())
                if (cat.fixed.contains(name)) fixed.insert(name);
            if (o.contains("producer") && o["producer"] != unit) continue;
            producers.append(QJsonObject{{"unit", unit}, {"sourceSha256", p["sourceSha256"]},
                {"functionBodies", QJsonArray::fromStringList(p["functionBodies"].toObject().keys())}});
        }
        QJsonObject row{{"id", s.id}, {"overlayId", m["overlayId"]}, {"shiftable", m["shiftable"]},
            {"retailRomStart", qint64(s.romStart)}, {"retailRomEnd", qint64(s.romEnd)},
            {"retailRomBytes", qint64(s.romEnd - s.romStart)}, {"vramStart", qint64(s.start)},
            {"bssEnd", qint64(s.bssEnd)}, {"reservationEnd", qint64(s.reservationEnd)},
            {"successorStart", next(cat.overlayPairs)},
            {"slabCeiling", next(cat.slabPairs, s.overlayId < 0 ? s.bssEnd : 0)},
            {"heapCeiling", qint64(s.overlayId == 15 ? 0x801ba710 : 0x80243db0)},
            {"fixedEarlyBootCallerCount", fixed.size()}, {"activeFeatureConflicts", conflicts(s, features)},
            {"producerCount", units.size()}};
        if (o["includeProducers"].toBool() || o.contains("producer")) row["producers"] = producers;
        rows.append(row);
    }
    return rows;
}
} // namespace

void registerScopeOperations(AgentRegistry &registry) {
    using namespace agent_schema;
    const auto optionalAddress = either({number(), type("null")});
    const auto producer = strictShape({{"unit", text()}, {"sourceSha256", text()},
                                       {"functionBodies", list(text())}},
                                      {"unit", "sourceSha256", "functionBodies"});
    QJsonObject fields{{"id", text()}, {"overlayId", optionalAddress}, {"shiftable", type("boolean")},
        {"retailRomStart", number()}, {"retailRomEnd", number()}, {"retailRomBytes", number()},
        {"vramStart", number()}, {"bssEnd", number()}, {"reservationEnd", number()},
        {"successorStart", optionalAddress}, {"slabCeiling", optionalAddress}, {"heapCeiling", number()},
        {"fixedEarlyBootCallerCount", number()}, {"activeFeatureConflicts", list(text())},
        {"producerCount", number()}};
    const auto required = fields.keys();
    fields["producers"] = list(producer);
    registry.add("scopes", scopes, readOnly, arrayPage,
                 "Inspect overlay and direct DMA limits, active ownership and movable KMC sources",
                 {{"scope", text()}, {"overlayId", QJsonObject{{"type", "integer"}, {"minimum", 0}, {"maximum", 18}}},
                  {"producer", text()}, {"shiftableOnly", type("boolean")}, {"includeProducers", type("boolean")}},
                 {}, list(strictShape(fields, required)), {{"overlayId", 0}, {"includeProducers", true}});
}
} // namespace lordly
