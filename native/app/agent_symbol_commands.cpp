#include "app/agent_operations.h"
#include "app/agent_schema.h"
#include "app/agent_xref_scan.h"
#include "app/agent_xrefs.h"
#include "engine/project.h"
#include <QRegularExpression>
#include <algorithm>

namespace lordly {
using namespace agent_xrefs;

QJsonObject lookupAgentSymbol(const QDir &root, const QByteArray &romBytes, const QString &name,
                              const QString &placement) {
    QString trimmed = name.trimmed();
    if (trimmed.isEmpty())
        throw Error("symbol name is required");

    const auto idx = AgentSymbolIndex::load(root);
    if (!idx->findTarget(trimmed) && idx->findRegionsByName(trimmed).isEmpty()) {
        const qsizetype colonPos = trimmed.indexOf(":.");
        if (colonPos > 0)
            trimmed = trimmed.left(colonPos);
    }
    const QString lower = trimmed.toLower();

    QJsonObject ownerObj;
    QJsonObject regionObj;
    QString canonicalName = trimmed;
    QJsonArray matches;
    XrefTargetSpec spec;
    spec.label = trimmed;
    spec.symbolNamesLower.insert(lower);

    // 1. Check accepted C targets (including multi-function owners & interior helpers).
    if (const auto *target = idx->findTarget(trimmed)) {
        canonicalName = target->canonicalName;
        spec.symbolNamesLower.insert(canonicalName.toLower());
        ownerObj = idx->owners()[target->ownerIndex].toObject();
        QJsonArray matchedRanges;
        for (const auto &r : target->ranges) {
            if (!placement.isEmpty() && r.placement != placement)
                continue;
            spec.targetRanges.append(r);
            spec.exactTargetRams.insert(r.ramAddress);
            matchedRanges.append(QJsonObject{{"romOffset", r.romOffset},
                                             {"romOffsetHex", hexOffset(r.romOffset)},
                                             {"ramAddress", qint64(r.ramAddress)},
                                             {"ramAddressHex", hex32(r.ramAddress)},
                                             {"size", r.size},
                                             {"placement", r.placement}});
        }
        QJsonObject matchedTarget{{"name", target->canonicalName},
                                  {"entryScope", target->entryScope},
                                  {"ranges", matchedRanges}};
        if (!target->enclosingSymbol.isEmpty())
            matchedTarget["enclosingSymbol"] = target->enclosingSymbol;
        ownerObj["matchedTarget"] = matchedTarget;

        auto row = agent_knowledge::memberRow(ownerObj, target->ownerIndex, target->canonicalName);
        row["matchedTarget"] = matchedTarget;
        matches.append(row);
    }

    // 2. Check adaptation aliases.
    for (int aIdx : idx->findAliasesByName(trimmed)) {
        const auto &al = idx->aliases()[aIdx];
        if (ownerObj.isEmpty() && canonicalName == trimmed)
            canonicalName = al.name;
        spec.exactTargetRams.insert(al.ramAddress);
        spec.targetRanges.append(PlacedCodeRange{-1, al.ramAddress, 4, {}, true});
        matches.append(QJsonObject{
            {"kind", "alias"},
            {"name", al.name},
            {"path", al.path},
            {"ramAddress", qint64(al.ramAddress)},
            {"ramAddressHex", hex32(al.ramAddress)},
            {"ownerCandidates", agent_knowledge::ownersAt(idx->ownership(), al.ramAddress)},
            {"status", "editor module binding; descriptive name is not proof of game semantics"},
            {"evidence", agent_knowledge::evidence(al.path, "shipped editor adaptation metadata", 0,
                                                   al.jsonPointer)},
            {"next", QJsonArray{QJsonObject{
                         {"op", "read"}, {"path", al.path}, {"line", 1}, {"count", 80}}}}});
    }

    // 3. Check physical US Rev 0 regions (unmatched assembly functions & data symbols).
    auto regionIndices = idx->findRegionsByName(trimmed);
    if (regionIndices.isEmpty() && !spec.targetRanges.isEmpty() &&
        spec.targetRanges[0].romOffset >= 0) {
        const int byRom = idx->findRegionByRomOffset(spec.targetRanges[0].romOffset);
        if (byRom >= 0 && idx->regions()[byRom].romOffset == spec.targetRanges[0].romOffset)
            regionIndices.append(byRom);
    }
    for (int regIdx : regionIndices) {
        const auto &reg = idx->regions()[regIdx];
        if (!reg.name.isEmpty())
            spec.symbolNamesLower.insert(reg.name.toLower());
        if (ownerObj.isEmpty() && canonicalName == trimmed)
            canonicalName = reg.name;
        const auto rawReg = idx->romIndexDoc()["regions"].toArray()[regIdx].toObject();
        auto fullReg = agent_knowledge::regionRow(rawReg, idx->romIndexDoc());
        if (!placement.isEmpty()) {
            QJsonArray selected;
            for (const auto &p : fullReg["placements"].toArray())
                if (p.toObject()["name"] == placement)
                    selected.append(p);
            if (selected.isEmpty())
                continue;
            fullReg["placements"] = selected;
        }
        if (regionObj.isEmpty())
            regionObj = fullReg;
        if (ownerObj.isEmpty())
            matches.append(fullReg);
        for (const auto &pl : reg.placements) {
            if (!placement.isEmpty() && pl.placement != placement)
                continue;
            spec.exactTargetRams.insert(pl.ramAddress);
            if (ownerObj.isEmpty())
                spec.targetRanges.append(pl);
        }
    }

    // 4. Case-insensitive linker binding references across accepted C owners.
    QJsonArray referencedBy;
    QJsonArray resolvedRefs;
    int referenceTotal = 0;
    for (const auto &binding : idx->ownership().bindings) {
        const bool byName = spec.symbolNamesLower.contains(binding.name.toLower());
        const quint32 boundAddr = quint32(binding.address.toInteger());
        const bool byAddr =
            (!ownerObj.isEmpty() &&
             ownerObj["matchedTarget"].toObject()["entryScope"] == "enclosing-owner")
                ? false
                : spec.exactTargetRams.contains(boundAddr);
        if (!byName && !byAddr)
            continue;
        const auto row = idx->owners().at(binding.owner).toObject();
        if (byName) {
            if (canonicalName.isEmpty())
                canonicalName = binding.name;
            if (isRdramAddress(boundAddr))
                spec.exactTargetRams.insert(normalizeKseg0(boundAddr));
            referencedBy.append(QJsonObject{{"source", row["source"]},
                                            {"targets", row["targets"]},
                                            {"boundName", binding.name},
                                            {"linkedAddress", binding.address}});
        }
        ++referenceTotal;
        if (resolvedRefs.size() < 100)
            resolvedRefs.append(QJsonObject{
                {"kind", "linker dependency"},
                {"source", row["source"]},
                {"targets", row["targets"]},
                {"boundName", binding.name},
                {"ramAddress", binding.address},
                {"qualification", "Binding metadata does not establish a call, read or write. "
                                  "Address-only joins may cross overlay contexts."}});
    }

    if (ownerObj.isEmpty() && regionObj.isEmpty() && matches.isEmpty() && referencedBy.isEmpty() &&
        resolvedRefs.isEmpty()) {
        static const QRegularExpression romFuncSym("^func_([0-9a-fA-F]{6,8})$",
                                                   QRegularExpression::CaseInsensitiveOption);
        const auto fm = romFuncSym.match(trimmed);
        if (fm.hasMatch()) {
            bool ok = false;
            const qint64 romOff = fm.captured(1).toLongLong(&ok, 16);
            if (ok && romOff < 0x04000000LL && (romOff % 4) == 0) {
                const int regIdx = idx->findRegionByRomOffset(romOff);
                if (regIdx >= 0) {
                    const auto &reg = idx->regions()[regIdx];
                    const qint64 remSize = std::max<qint64>(4, (reg.romOffset + reg.size) - romOff);
                    canonicalName = trimmed;
                    const auto rawReg = idx->romIndexDoc()["regions"].toArray()[regIdx].toObject();
                    auto fullReg = agent_knowledge::regionRow(rawReg, idx->romIndexDoc());
                    fullReg["relation"] = "containing physical region for interior ROM offset";
                    fullReg["entryRomOffset"] = romOff;
                    fullReg["entryRomOffsetHex"] = hexOffset(romOff);
                    regionObj = fullReg;
                    matches.append(fullReg);
                    for (const auto &pl : idx->placementsForRomRange(
                             romOff, remSize, reg.kind == "code" && reg.processor.isEmpty())) {
                        spec.exactTargetRams.insert(pl.ramAddress);
                        spec.targetRanges.append(pl);
                    }
                }
            }
        }
    }

    if (ownerObj.isEmpty() && regionObj.isEmpty() && matches.isEmpty() && referencedBy.isEmpty() &&
        resolvedRefs.isEmpty()) {
        static const QRegularExpression rdramSym(
            "^([DBg]|jtbl|rodata|func)_([8aA]0[0-7][0-9a-fA-F]{5})$");
        const auto m = rdramSym.match(trimmed);
        if (m.hasMatch()) {
            bool ok = false;
            const quint32 parsed = normalizeKseg0(m.captured(2).toUInt(&ok, 16));
            if (ok && isRdramAddress(parsed)) {
                canonicalName = trimmed;
                spec.exactTargetRams.insert(parsed);
                matches.append(QJsonObject{{"kind", "ram-symbol"},
                                           {"name", trimmed},
                                           {"ramAddress", qint64(parsed)},
                                           {"ramAddressHex", hex32(parsed)}});
            }
        }
    }

    if (ownerObj.isEmpty() && regionObj.isEmpty() && matches.isEmpty() && referencedBy.isEmpty() &&
        resolvedRefs.isEmpty()) {
        throw Error("Unknown game symbol: " + trimmed);
    }

    // 5. Scan direct calls & outgoing calls/data when US Rev 0 ROM bytes are supplied.
    QJsonObject directCalls{
        {"available", !romBytes.isEmpty()},
        {"limit", 100},
        {"scope", "Direct MIPS JAL/J encodings in indexed US Rev 0 code ranges of the loaded input "
                  "ROM, using this symbol's exact placed entry address(es)."},
        {"qualification",
         "An encoded call is not proof of execution or reachability. Shared RAM addresses can "
         "target different overlay occupants; check coexistence. JALR, indirect calls and "
         "unindexed code are not covered."}};

    QJsonArray outgoingCalls, outgoingData;
    if (!romBytes.isEmpty()) {
        const bool exactCallable =
            ownerObj.isEmpty() ||
            ownerObj["matchedTarget"].toObject()["entryScope"].toString("exact") == "exact";
        if (exactCallable && !spec.exactTargetRams.isEmpty()) {
            XrefTargetSpec callSpec;
            callSpec.label = canonicalName;
            callSpec.exactTargetRams = spec.exactTargetRams;
            for (const auto &r : spec.targetRanges)
                callSpec.targetRanges.append(
                    PlacedCodeRange{r.romOffset, r.ramAddress, 4, r.placement, r.code});
            const auto scanned = scanRomXrefs(*idx, romBytes, callSpec, true, false, false, 100);
            directCalls["items"] = scanned.incomingCalls;
            directCalls["total"] = scanned.incomingCallTotal;
            directCalls["truncated"] = scanned.incomingCallTotal > scanned.incomingCalls.size();
            directCalls["unplacedCodeRegions"] = scanned.unplacedCodeRegions;
        } else {
            directCalls["items"] = QJsonArray{};
            directCalls["total"] = 0;
            directCalls["truncated"] = false;
            directCalls["note"] =
                "Symbol is an interior function sharing an unsplit C section; inspect its C source "
                "or callers by name in referencedBy.";
        }

        for (const auto &r : spec.targetRanges)
            collectOutgoingFromRange(*idx, romBytes, r, outgoingCalls, outgoingData, 100);
    } else {
        directCalls["reason"] = "Instruction evidence requires a US Rev 0 input ROM.";
    }

    QJsonArray nextOps{QJsonObject{{"op", "xrefs"}, {"name", canonicalName}},
                       QJsonObject{{"op", "search"}, {"query", canonicalName}, {"limit", 20}}};
    if (!ownerObj.isEmpty())
        nextOps.prepend(QJsonObject{
            {"op", "read"}, {"path", ownerObj["source"].toString()}, {"line", 1}, {"count", 80}});
    else if (!regionObj.isEmpty())
        nextOps.prepend(QJsonObject{{"op", "region"}, {"name", regionObj["name"].toString()}});

    QJsonObject resolved{{"schemaVersion", 1},
                         {"name", trimmed},
                         {"canonicalName", canonicalName},
                         {"matches", matches},
                         {"references", resolvedRefs},
                         {"referenceTotal", referenceTotal},
                         {"referencesTruncated", referenceTotal > resolvedRefs.size()},
                         {"directCalls", directCalls},
                         {"outgoingCalls", outgoingCalls},
                         {"outgoingDataReferences", outgoingData},
                         {"notes", agent_knowledge::notes()},
                         {"next", nextOps}};

    QJsonObject out{{"name", trimmed},
                    {"canonicalName", canonicalName},
                    {"owner", ownerObj},
                    {"referencedBy", referencedBy},
                    {"resolved", resolved}};
    if (!regionObj.isEmpty())
        out["region"] = regionObj;
    return out;
}

QJsonObject lookupAgentSymbolRequest(const QDir &root, const QByteArray &romBytes,
                                     const QJsonObject &request) {
    const bool hasName =
        request.contains("name") && !request["name"].toString().trimmed().isEmpty();
    const bool hasAddress = request.contains("address");
    const bool hasOffset = request.contains("offset");
    if (int(hasName) + int(hasAddress) + int(hasOffset) != 1)
        throw Error("symbol requires exactly one of name, address, or offset");
    if (hasName)
        return lookupAgentSymbol(root, romBytes, request["name"].toString());
    const auto idx = AgentSymbolIndex::load(root);
    if (hasAddress) {
        const qint64 raw = agentUInt32(request["address"], "address");
        if (!isRdramAddress(quint32(raw)))
            throw Error("symbol address must be in KSEG0/KSEG1 RDRAM (0x80000000..0x807fffff): " +
                        hex32(raw));
        const quint32 norm = normalizeKseg0(quint32(raw));
        const QString reqPlacement = request.value("placement").toString().trimmed();

        struct AddrHit {
            QString symbol;
            QString kind;
            QString placement;
            qint64 romOffset = -1;
            qint64 offsetInSymbol = 0;
            bool exact = false;
            bool isCode = false;
            bool isC = false;
        };
        QVector<AddrHit> hits;
        for (const auto &reg : idx->regions()) {
            for (const auto &pl : reg.placements) {
                if (!reqPlacement.isEmpty() &&
                    pl.placement.compare(reqPlacement, Qt::CaseInsensitive) != 0)
                    continue;
                if (norm >= pl.ramAddress && norm < pl.ramAddress + quint32(pl.size)) {
                    const qint64 delta = qint64(norm - pl.ramAddress);
                    QString sym = !reg.ownerSymbol.isEmpty() ? reg.ownerSymbol : reg.name;
                    const qsizetype colonPos = sym.indexOf(":.");
                    if (colonPos > 0)
                        sym = sym.left(colonPos);
                    hits.append(AddrHit{sym, reg.kind, pl.placement, pl.romOffset + delta, delta,
                                        delta == 0, pl.code || reg.kind == "code",
                                        !reg.ownerSymbol.isEmpty()});
                }
            }
        }
        if (reqPlacement.isEmpty()) {
            for (const auto &al : idx->aliases()) {
                if (al.ramAddress == norm)
                    hits.append(
                        AddrHit{al.name, QStringLiteral("alias"), {}, -1, 0, true, true, false});
            }
        }
        std::sort(hits.begin(), hits.end(), [](const AddrHit &a, const AddrHit &b) {
            if (a.exact != b.exact)
                return a.exact > b.exact;
            if (a.isCode != b.isCode)
                return a.isCode > b.isCode;
            if (a.isC != b.isC)
                return a.isC > b.isC;
            if (a.offsetInSymbol != b.offsetInSymbol)
                return a.offsetInSymbol < b.offsetInSymbol;
            return a.symbol < b.symbol;
        });

        QString primary;
        qint64 offsetInSymbol = 0;
        if (!hits.isEmpty()) {
            primary = hits.first().symbol;
            offsetInSymbol = hits.first().offsetInSymbol;
        } else {
            idx->resolveRamSymbol(norm, reqPlacement, false, &primary);
            const qsizetype colonPos = primary.indexOf(":.");
            if (colonPos > 0)
                primary = primary.left(colonPos);
            if (primary.isEmpty())
                primary = QString("D_%1").arg(norm, 8, 16, QChar('0'));
        }

        auto out = lookupAgentSymbol(root, romBytes, primary);
        out["queriedAddress"] = qint64(norm);
        out["queriedAddressHex"] = hex32(norm);
        if (offsetInSymbol > 0)
            out["offsetInSymbol"] = offsetInSymbol;
        if (!hits.isEmpty()) {
            QJsonArray candidatesJson;
            for (const auto &h : hits) {
                QJsonObject cObj{{"symbol", h.symbol},
                                 {"kind", h.kind},
                                 {"placement", h.placement},
                                 {"offsetInSymbol", h.offsetInSymbol}};
                if (h.romOffset >= 0) {
                    cObj["romOffset"] = h.romOffset;
                    cObj["romOffsetHex"] = hexOffset(h.romOffset);
                }
                candidatesJson.append(cObj);
            }
            out["addressCandidates"] = candidatesJson;
        }
        return out;
    }
    const qint64 off = agentUInt32(request["offset"], "offset");
    const int regIdx = idx->findRegionByRomOffset(off);
    if (regIdx < 0)
        throw Error("No physical ROM region covers offset " + hexOffset(off));
    const auto &reg = idx->regions()[regIdx];
    const auto requested = request["placement"].toString().trimmed();
    QString placement;
    for (const auto &pl : reg.placements)
        if (!pl.placement.compare(requested, Qt::CaseInsensitive))
            placement = pl.placement;
    if (!requested.isEmpty() && placement.isEmpty())
        throw Error("No matching placement for this ROM offset: " + requested);
    auto out = lookupAgentSymbol(root, romBytes, reg.name, placement);
    out["queriedOffset"] = off;
    out["queriedOffsetHex"] = hexOffset(off);
    out["offsetInRegion"] = off - reg.romOffset;
    return out;
}

namespace {
QJsonValue symbol(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    const auto &root = ctx.library;
    return lookupAgentSymbolRequest(
        root, p.runtimeRom().revision() == 0 ? p.runtimeRom().bytes() : QByteArray(), o);
}
} // namespace

void registerSymbolOperations(AgentRegistry &registry) {
    using namespace agent_schema;
    registry.add(
        "symbol", symbol, readOnly, noPage,
        "name, address, or offset; matched C function, unmatched assembly region or alias, "
        "exact ranges, linker bindings, direct callers and outgoing callees",
        {{"name", text()}, {"address", intOrHex()}, {"offset", intOrHex()}, {"placement", text()}},
        {},
        shape({{"name", text()},
               {"canonicalName", text()},
               {"queriedAddress", number()},
               {"queriedAddressHex", text()},
               {"queriedOffset", number()},
               {"queriedOffsetHex", text()},
               {"offsetInSymbol", number()},
               {"offsetInRegion", number()},
               {"addressCandidates", list(object())},
               {"owner", object()},
               {"region", object()},
               {"referencedBy", list(object())},
               {"resolved", object()}},
              {"name", "canonicalName", "owner", "referencedBy", "resolved"}),
        {{"name", "battle_roster_reset_member_fatigue"}},
        "Accepts name, address (0x80......), or ROM offset (with optional placement filter). "
        "Resolves accepted C functions, unmatched US Rev 0 assembly/data regions, and module aliases.");
}
} // namespace lordly
