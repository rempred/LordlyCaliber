#include "app/agent_xref_scan.h"
#include "app/agent_disassembly.h"
#include "engine/rom.h"
#include <algorithm>

namespace lordly::agent_xrefs {
QString hex32(qint64 value) { return QString("0x%1").arg(quint32(value), 8, 16, QChar('0')); }

QString hexOffset(qint64 value) { return QString("0x%1").arg(value, 8, 16, QChar('0')); }

bool isRdramAddress(quint32 addr) {
    return (addr >= 0x80000000u && addr < 0x80800000u) ||
           (addr >= 0xa0000000u && addr < 0xa0800000u);
}

quint32 normalizeKseg0(quint32 addr) {
    return (addr >= 0xa0000000u && addr < 0xa0800000u) ? (addr - 0x20000000u) : addr;
}

namespace {
bool matchesTargetRange(quint32 addr, const XrefTargetSpec &spec,
                        PlacedCodeRange *matchedOut = nullptr) {
    if (spec.exactTargetRams.contains(addr)) {
        for (const auto &r : spec.targetRanges) {
            if (r.ramAddress == addr) {
                if (matchedOut)
                    *matchedOut = r;
                return true;
            }
        }
        if (matchedOut)
            *matchedOut = PlacedCodeRange{-1, addr, 4, {}, true};
        return true;
    }
    for (const auto &r : spec.targetRanges) {
        if (r.size > 0 && addr >= r.ramAddress && addr < r.ramAddress + quint32(r.size)) {
            if (matchedOut)
                *matchedOut = r;
            return true;
        }
    }
    return false;
}
} // namespace

ScannedXrefs scanRomXrefs(const AgentSymbolIndex &idx, const QByteArray &romBytes,
                          const XrefTargetSpec &spec, bool wantCalls, bool wantData,
                          bool wantPointers, int limit) {
    ScannedXrefs out;
    if (romBytes.isEmpty())
        return out;

    QSet<QString> seenCalls, seenData, seenPointers;

    for (const auto &reg : idx.regions()) {
        if (reg.romOffset < 0 || reg.size < 4 || reg.romOffset + reg.size > romBytes.size() ||
            (reg.romOffset % 4) != 0)
            continue;

        const bool isCpuCode = (reg.kind == "code" && reg.processor.isEmpty());
        const bool isDataRegion = (reg.kind == "data" || reg.kind == "rodata");

        if (isCpuCode && (wantCalls || wantData)) {
            if (reg.placements.isEmpty()) {
                ++out.unplacedCodeRegions;
                continue;
            }
            for (const auto &map : reg.placements) {
                if (!wantData) {
                    // Fast JAL/J-only scan when data xrefs are not requested.
                    for (qint64 delta = 0; delta + 4 <= reg.size; delta += 4) {
                        const qint64 at = reg.romOffset + delta;
                        const quint32 word = u32(romBytes, at);
                        const int op = int(word >> 26);
                        if (op != 2 && op != 3)
                            continue;
                        const quint32 pc = map.ramAddress + quint32(delta);
                        const quint32 dest = ((pc + 4) & 0xf0000000u) | ((word & 0x03ffffffu) << 2);
                        if (!spec.exactTargetRams.contains(dest) && !matchesTargetRange(dest, spec))
                            continue;
                        PlacedCodeRange matched;
                        matchesTargetRange(dest, spec, &matched);
                        const QString key =
                            QString("%1/%2/%3").arg(at).arg(map.placement).arg(dest);
                        if (seenCalls.contains(key))
                            continue;
                        seenCalls.insert(key);
                        ++out.incomingCallTotal;
                        if (out.incomingCalls.size() < limit) {
                            const QString callerSym =
                                idx.resolveCallerSymbol(at, pc, map.placement);
                            out.incomingCalls.append(QJsonObject{
                                {"kind", op == 3 ? "encoded direct call" : "encoded direct jump"},
                                {"instruction", op == 3 ? "jal" : "j"},
                                {"romOffset", at},
                                {"romOffsetHex", hexOffset(at)},
                                {"ramAddress", qint64(pc)},
                                {"ramAddressHex", hex32(pc)},
                                {"word", qint64(word)},
                                {"targetRamAddress", qint64(dest)},
                                {"targetRamAddressHex", hex32(dest)},
                                {"callerSymbol", callerSym},
                                {"callerRegion", reg.name},
                                {"callerAssembly", reg.assembly},
                                {"callerPlacement", map.placement},
                                {"callerPlacementCount", reg.placements.size()},
                                {"targetPlacement", matched.placement},
                                {"coexistence",
                                 idx.classifyCoexistence(map.placement, matched.placement)},
                                {"evidence",
                                 "Instruction word read from normalized loaded input ROM; "
                                 "caller range and placement from shipped rom-index.json"},
                                {"next", QJsonArray{QJsonObject{
                                             {"op", "assembly"},
                                             {"offset", std::max<qint64>(0, at - 8)},
                                             {"size", 24},
                                             {"address", qint64(pc - (at >= 8 ? 8 : 0))}}}}});
                        }
                    }
                } else {
                    // Full stateful block scan for both JAL/J and %hi/%lo effective addresses.
                    const auto decoded = disassembleGameBlock(romBytes, qsizetype(reg.romOffset),
                                                              qsizetype(reg.size), map.ramAddress,
                                                              true, nullptr, map.placement);
                    for (const auto &ins : decoded) {
                        if (wantCalls && ins.hasTargetAddress &&
                            (ins.access == "call" || ins.access == "jump")) {
                            PlacedCodeRange matched;
                            if (matchesTargetRange(ins.targetAddress, spec, &matched)) {
                                const QString key = QString("%1/%2/%3")
                                                        .arg(ins.offset)
                                                        .arg(map.placement)
                                                        .arg(ins.targetAddress);
                                if (!seenCalls.contains(key)) {
                                    seenCalls.insert(key);
                                    ++out.incomingCallTotal;
                                    if (out.incomingCalls.size() < limit) {
                                        const QString callerSym = idx.resolveCallerSymbol(
                                            ins.offset, ins.address, map.placement);
                                        out.incomingCalls.append(QJsonObject{
                                            {"kind", ins.access == "call" ? "encoded direct call"
                                                                          : "encoded direct jump"},
                                            {"instruction", ins.access == "call" ? "jal" : "j"},
                                            {"romOffset", ins.offset},
                                            {"romOffsetHex", hexOffset(ins.offset)},
                                            {"ramAddress", qint64(ins.address)},
                                            {"ramAddressHex", hex32(ins.address)},
                                            {"word", qint64(ins.word)},
                                            {"targetRamAddress", qint64(ins.targetAddress)},
                                            {"targetRamAddressHex", hex32(ins.targetAddress)},
                                            {"callerSymbol", callerSym},
                                            {"callerRegion", reg.name},
                                            {"callerAssembly", reg.assembly},
                                            {"callerPlacement", map.placement},
                                            {"callerPlacementCount", reg.placements.size()},
                                            {"targetPlacement", matched.placement},
                                            {"coexistence", idx.classifyCoexistence(
                                                                map.placement, matched.placement)},
                                            {"evidence",
                                             "Instruction word read from normalized loaded input "
                                             "ROM; caller range and placement from shipped "
                                             "rom-index.json"},
                                            {"next", QJsonArray{QJsonObject{
                                                         {"op", "assembly"},
                                                         {"offset", ins.offset},
                                                         {"size", 16},
                                                         {"address", qint64(ins.address)}}}}});
                                    }
                                }
                            }
                        }
                        if (wantData && ins.hasEffectiveAddress) {
                            const quint32 norm = normalizeKseg0(ins.effectiveAddress);
                            PlacedCodeRange matched;
                            if (matchesTargetRange(norm, spec, &matched)) {
                                const QString key = QString("%1/%2/%3")
                                                        .arg(ins.offset)
                                                        .arg(map.placement)
                                                        .arg(norm);
                                if (!seenData.contains(key)) {
                                    seenData.insert(key);
                                    ++out.incomingDataTotal;
                                    if (out.incomingData.size() < limit) {
                                        const QString callerSym = idx.resolveCallerSymbol(
                                            ins.offset, ins.address, map.placement);
                                        out.incomingData.append(QJsonObject{
                                            {"kind", "paired hi/lo effective address"},
                                            {"access", ins.access},
                                            {"instruction", ins.instruction},
                                            {"romOffset", ins.offset},
                                            {"romOffsetHex", hexOffset(ins.offset)},
                                            {"ramAddress", qint64(ins.address)},
                                            {"ramAddressHex", hex32(ins.address)},
                                            {"effectiveAddress", qint64(ins.effectiveAddress)},
                                            {"effectiveAddressHex", hex32(ins.effectiveAddress)},
                                            {"callerSymbol", callerSym},
                                            {"callerRegion", reg.name},
                                            {"callerPlacement", map.placement},
                                            {"targetPlacement", matched.placement},
                                            {"coexistence",
                                             idx.classifyCoexistence(map.placement,
                                                                     matched.placement)}});
                                    }
                                }
                            }
                        }
                    }
                }
            }
        } else if (isDataRegion && wantPointers && !reg.placements.isEmpty()) {
            for (const auto &map : reg.placements) {
                for (qint64 delta = 0; delta + 4 <= reg.size; delta += 4) {
                    const qint64 at = reg.romOffset + delta;
                    const quint32 word = u32(romBytes, at);
                    if (!isRdramAddress(word))
                        continue;
                    const quint32 norm = normalizeKseg0(word);
                    PlacedCodeRange matched;
                    if (!matchesTargetRange(norm, spec, &matched))
                        continue;
                    const QString key = QString("%1/%2/%3").arg(at).arg(map.placement).arg(norm);
                    if (seenPointers.contains(key))
                        continue;
                    seenPointers.insert(key);
                    ++out.incomingPointerTotal;
                    if (out.incomingPointers.size() < limit) {
                        out.incomingPointers.append(QJsonObject{
                            {"kind", "data pointer word"},
                            {"romOffset", at},
                            {"romOffsetHex", hexOffset(at)},
                            {"ramAddress", qint64(map.ramAddress + quint32(delta))},
                            {"ramAddressHex", hex32(map.ramAddress + quint32(delta))},
                            {"pointerValue", qint64(word)},
                            {"pointerValueHex", hex32(word)},
                            {"dataRegion", reg.name},
                            {"dataPlacement", map.placement},
                            {"targetPlacement", matched.placement},
                            {"coexistence",
                             idx.classifyCoexistence(map.placement, matched.placement)}});
                    }
                }
            }
        }
    }
    return out;
}

void collectOutgoingFromRange(const AgentSymbolIndex &idx, const QByteArray &romBytes,
                              const PlacedCodeRange &range, QJsonArray &outgoingCalls,
                              QJsonArray &outgoingData, int limit, const QString &kind) {
    if (kind == "pointers" || !range.code || range.romOffset < 0 || range.size < 4 ||
        range.romOffset + range.size > romBytes.size())
        return;
    const auto decoded =
        disassembleGameBlock(romBytes, qsizetype(range.romOffset), qsizetype(range.size),
                             range.ramAddress, true, &idx, range.placement);
    for (const auto &ins : decoded) {
        if (ins.hasTargetAddress && (ins.access == "call" || ins.access == "jump") &&
            kind != "data" && outgoingCalls.size() < limit) {
            outgoingCalls.append(QJsonObject{{"access", ins.access},
                                             {"instruction", ins.instruction},
                                             {"romOffset", ins.offset},
                                             {"romOffsetHex", hexOffset(ins.offset)},
                                             {"ramAddress", qint64(ins.address)},
                                             {"ramAddressHex", hex32(ins.address)},
                                             {"targetAddress", qint64(ins.targetAddress)},
                                             {"targetAddressHex", hex32(ins.targetAddress)},
                                             {"targetSymbol", ins.targetSymbol},
                                             {"comment", ins.comment},
                                             {"callerPlacement", range.placement}});
        }
        if (kind != "calls" && ins.hasEffectiveAddress && outgoingData.size() < limit) {
            outgoingData.append(QJsonObject{{"access", ins.access},
                                            {"instruction", ins.instruction},
                                            {"romOffset", ins.offset},
                                            {"romOffsetHex", hexOffset(ins.offset)},
                                            {"ramAddress", qint64(ins.address)},
                                            {"ramAddressHex", hex32(ins.address)},
                                            {"effectiveAddress", qint64(ins.effectiveAddress)},
                                            {"effectiveAddressHex", hex32(ins.effectiveAddress)},
                                            {"effectiveSymbol", ins.effectiveSymbol},
                                            {"comment", ins.comment},
                                            {"callerPlacement", range.placement}});
        }
    }
}
} // namespace lordly::agent_xrefs
