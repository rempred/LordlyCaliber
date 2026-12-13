#include "app/agent_xrefs.h"
#include "app/agent_operations.h"
#include "app/agent_schema.h"
#include "app/agent_xref_scan.h"
#include "engine/project.h"
#include <QRegularExpression>
#include <algorithm>

namespace lordly {
using namespace agent_xrefs;

QJsonObject queryAgentXrefs(const QDir &root, const QByteArray &romBytes,
                            const QJsonObject &request) {
    if (romBytes.isEmpty())
        throw Error("xrefs requires a US Rev 0 input ROM");
    const bool hasName =
        request.contains("name") && !request["name"].toString().trimmed().isEmpty();
    const bool hasAddress = request.contains("address");
    if (hasName == hasAddress)
        throw Error("xrefs requires either name or address (with space ram or rom), not both");

    const QString direction =
        request.contains("direction") ? request["direction"].toString() : "both";
    if (!QStringList{"incoming", "outgoing", "both"}.contains(direction))
        throw Error("xrefs direction must be incoming, outgoing or both");

    const QString kind = request.contains("kind") ? request["kind"].toString() : "all";
    if (!QStringList{"all", "calls", "data", "pointers"}.contains(kind))
        throw Error("xrefs kind must be all, calls, data or pointers");

    const qint64 limitVal =
        request.contains("limit") ? agentUInt32(request["limit"], "limit") : 100;
    if (limitVal < 1 || limitVal > 200)
        throw Error("xrefs limit must be between 1 and 200");
    const int limit = int(limitVal);
    const qint64 size = request.contains("size") ? agentUInt32(request["size"], "size") : 4;
    if (size < 1 || size > 0x100000)
        throw Error("xrefs size must be between 1 and 1048576");

    const auto idx = AgentSymbolIndex::load(root);
    XrefTargetSpec spec;
    QString canonicalName;

    if (hasName) {
        const QString name = request["name"].toString().trimmed();
        spec.label = name;
        spec.symbolNamesLower.insert(name.toLower());
        if (const auto *target = idx->findTarget(name)) {
            canonicalName = target->canonicalName;
            for (const auto &r : target->ranges) {
                spec.targetRanges.append(r);
                spec.exactTargetRams.insert(r.ramAddress);
            }
        }
        for (int aIdx : idx->findAliasesByName(name)) {
            const auto &al = idx->aliases()[aIdx];
            if (canonicalName.isEmpty())
                canonicalName = al.name;
            spec.exactTargetRams.insert(al.ramAddress);
            spec.targetRanges.append(PlacedCodeRange{-1, al.ramAddress, 4, {}, true});
        }
        for (int regIdx : idx->findRegionsByName(name)) {
            const auto &reg = idx->regions()[regIdx];
            if (canonicalName.isEmpty())
                canonicalName = reg.name;
            for (const auto &pl : reg.placements) {
                spec.exactTargetRams.insert(pl.ramAddress);
                if (spec.targetRanges.isEmpty())
                    spec.targetRanges.append(pl);
            }
        }
        if (spec.targetRanges.isEmpty() && spec.exactTargetRams.isEmpty()) {
            for (const auto &binding : idx->ownership().bindings) {
                if (binding.name.compare(name, Qt::CaseInsensitive) != 0)
                    continue;
                const quint32 boundAddr = quint32(binding.address.toInteger());
                if (!isRdramAddress(boundAddr))
                    continue;
                const quint32 norm = normalizeKseg0(boundAddr);
                if (canonicalName.isEmpty())
                    canonicalName = binding.name;
                if (!spec.exactTargetRams.contains(norm)) {
                    spec.exactTargetRams.insert(norm);
                    spec.targetRanges.append(PlacedCodeRange{-1, norm, 4, {}, false});
                }
            }
        }
        if (spec.targetRanges.isEmpty() && spec.exactTargetRams.isEmpty()) {
            static const QRegularExpression romFuncSym("^func_([0-9a-fA-F]{6,8})$",
                                                       QRegularExpression::CaseInsensitiveOption);
            const auto fm = romFuncSym.match(name);
            if (fm.hasMatch()) {
                bool ok = false;
                const qint64 romOff = fm.captured(1).toLongLong(&ok, 16);
                if (ok && romOff < 0x04000000LL && (romOff % 4) == 0) {
                    const int regIdx = idx->findRegionByRomOffset(romOff);
                    if (regIdx >= 0) {
                        const auto &reg = idx->regions()[regIdx];
                        const qint64 remSize =
                            std::max<qint64>(4, (reg.romOffset + reg.size) - romOff);
                        canonicalName = name;
                        for (const auto &pl : idx->placementsForRomRange(
                                 romOff, remSize, reg.kind == "code" && reg.processor.isEmpty())) {
                            spec.exactTargetRams.insert(pl.ramAddress);
                            spec.targetRanges.append(pl);
                        }
                    }
                }
            }
        }
        if (spec.targetRanges.isEmpty() && spec.exactTargetRams.isEmpty()) {
            static const QRegularExpression rdramSym(
                "^([DBg]|jtbl|rodata|func)_([8aA]0[0-7][0-9a-fA-F]{5})$");
            const auto m = rdramSym.match(name);
            if (m.hasMatch()) {
                bool ok = false;
                const quint32 norm = normalizeKseg0(m.captured(2).toUInt(&ok, 16));
                if (ok && isRdramAddress(norm)) {
                    canonicalName = name;
                    spec.exactTargetRams.insert(norm);
                    spec.targetRanges.append(PlacedCodeRange{-1, norm, 4, {}, false});
                }
            }
        }
        if (spec.targetRanges.isEmpty() && spec.exactTargetRams.isEmpty())
            throw Error("Unknown game symbol or unplaced region for xrefs: " + name);
        if (request.contains("size")) {
            // An explicit byte window starts at the named entry, even for a split proof.
            auto first = spec.targetRanges.first();
            first.size = size;
            spec.targetRanges = {first};
            spec.exactTargetRams = {first.ramAddress};
        }
    } else {
        const qint64 addr = agentUInt32(request["address"], "address");
        QString space = request["space"].toString();
        if (space.isEmpty() && isRdramAddress(quint32(addr)))
            space = "ram";
        if (space != "ram" && space != "rom")
            throw Error("xrefs address requires space ram or rom");
        if (space == "rom") {
            const int regIdx = idx->findRegionByRomOffset(addr);
            const bool isCode = regIdx >= 0 && idx->regions()[regIdx].kind == "code" &&
                                idx->regions()[regIdx].processor.isEmpty();
            for (const auto &pl : idx->placementsForRomRange(addr, size, isCode)) {
                spec.targetRanges.append(pl);
                spec.exactTargetRams.insert(pl.ramAddress);
            }
            if (spec.targetRanges.isEmpty())
                throw Error("ROM offset has no known RAM placement in rom-index.json: " +
                            hexOffset(addr));
            canonicalName = idx->resolveCallerSymbol(addr, spec.targetRanges[0].ramAddress,
                                                     spec.targetRanges[0].placement);
        } else {
            if (!isRdramAddress(quint32(addr)))
                throw Error("RAM address must be in KSEG0/KSEG1 RDRAM (0x80000000..0x807fffff): " +
                            hex32(addr));
            const quint32 norm = normalizeKseg0(quint32(addr));
            spec.exactTargetRams.insert(norm);
            // Discover any matching physical regions at this RAM address for outgoing disassembly.
            for (const auto &reg : idx->regions()) {
                for (const auto &pl : reg.placements) {
                    if (norm >= pl.ramAddress && norm < pl.ramAddress + quint32(pl.size)) {
                        const qint64 delta = qint64(norm - pl.ramAddress);
                        spec.targetRanges.append(PlacedCodeRange{
                            pl.romOffset + delta, norm, std::min<qint64>(size, pl.size - delta),
                            pl.placement, reg.kind == "code" && reg.processor.isEmpty()});
                    }
                }
            }
            if (spec.targetRanges.isEmpty())
                spec.targetRanges.append(PlacedCodeRange{-1, norm, size, {}, false});
            idx->resolveRamSymbol(norm, {}, false, &canonicalName);
        }
        spec.label = hex32(addr);
    }

    QJsonArray targetRangeJson;
    for (const auto &r : spec.targetRanges) {
        targetRangeJson.append(
            QJsonObject{{"romOffset", r.romOffset},
                        {"romOffsetHex", r.romOffset >= 0 ? hexOffset(r.romOffset) : QString()},
                        {"ramAddress", qint64(r.ramAddress)},
                        {"ramAddressHex", hex32(r.ramAddress)},
                        {"size", r.size},
                        {"placement", r.placement},
                        {"code", r.code}});
    }

    QJsonObject result{{"schemaVersion", 1},
                       {"target", spec.label},
                       {"canonicalName", canonicalName},
                       {"ranges", targetRangeJson},
                       {"direction", direction},
                       {"kind", kind},
                       {"limit", limit}};

    if (direction == "incoming" || direction == "both") {
        const bool wantCalls = (kind == "all" || kind == "calls");
        const bool wantData = (kind == "all" || kind == "data");
        const bool wantPointers = (kind == "all" || kind == "pointers");
        // For call scanning, only match exact entry addresses when size wasn't explicitly widened,
        // or match the target range for address queries.
        XrefTargetSpec callSpec = spec;
        if (hasName && !request.contains("size")) {
            callSpec.targetRanges.clear();
            for (const auto &r : spec.targetRanges)
                callSpec.targetRanges.append(
                    PlacedCodeRange{r.romOffset, r.ramAddress, 4, r.placement, r.code});
        }
        const auto scannedCalls =
            wantCalls ? scanRomXrefs(*idx, romBytes, callSpec, true, false, false, limit)
                      : ScannedXrefs{};
        const auto scannedData =
            (wantData || wantPointers)
                ? scanRomXrefs(*idx, romBytes, spec, false, wantData, wantPointers, limit)
                : ScannedXrefs{};

        result["incomingCalls"] = QJsonObject{
            {"total", scannedCalls.incomingCallTotal},
            {"truncated", scannedCalls.incomingCallTotal > scannedCalls.incomingCalls.size()},
            {"items", scannedCalls.incomingCalls}};
        result["incomingDataAccesses"] = QJsonObject{
            {"total", scannedData.incomingDataTotal},
            {"truncated", scannedData.incomingDataTotal > scannedData.incomingData.size()},
            {"items", scannedData.incomingData}};
        result["incomingDataPointers"] = QJsonObject{
            {"total", scannedData.incomingPointerTotal},
            {"truncated", scannedData.incomingPointerTotal > scannedData.incomingPointers.size()},
            {"items", scannedData.incomingPointers}};
    }

    if (direction == "outgoing" || direction == "both") {
        QJsonArray outgoingCalls, outgoingData;
        for (const auto &r : spec.targetRanges)
            collectOutgoingFromRange(*idx, romBytes, r, outgoingCalls, outgoingData, limit, kind);
        result["outgoingCalls"] = outgoingCalls;
        result["outgoingDataAccesses"] = outgoingData;
    }

    return result;
}

namespace {
QJsonValue xrefs(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    const auto &root = ctx.library;
    if (p.runtimeRom().revision() != 0)
        throw Error("xrefs requires a US Rev 0 input ROM");
    return queryAgentXrefs(root, p.runtimeRom().bytes(), o);
}
} // namespace

void registerXrefOperations(AgentRegistry &registry) {
    using namespace agent_schema;
    registry.add(
        "xrefs", xrefs, readOnly, noPage,
        "name or address (space auto-inferred for 0x80......); incoming JAL/J callers, paired "
        "%hi/%lo global RAM reads/writes, data pointer words, outgoing callees/globals and "
        "coexistence",
        {{"name", text()},
         {"address", intOrHex()},
         {"space", options({"ram", "rom"})},
         {"size", intOrHex()},
         {"direction", options({"incoming", "outgoing", "both"})},
         {"kind", options({"all", "calls", "data", "pointers"})},
         {"limit", QJsonObject{{"type", "integer"}, {"minimum", 1}, {"maximum", 200}}}},
        {}, object(), {{"name", "g_player_character_records"}},
        "Traces incoming JAL/J calls, paired %hi/%lo global RAM reads/writes, .rodata pointer "
        "words, outgoing callees/globals, and overlay RAM coexistence. space defaults to \"ram\" "
        "for KSEG0/KSEG1 RDRAM addresses (0x80000000..0x807fffff).");
}
} // namespace lordly
