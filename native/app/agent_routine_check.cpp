#include "app/agent_routine_check.h"
#include "app/agent_routine_internal.h"
#include "app/agent_common.h"
#include <QJsonDocument>
#include <QFileInfo>
#include <optional>
#include <QSet>
#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>

namespace lordly {
using namespace agent_routine;

namespace agent_routine {
bool Observation::isFloating() const {
    return kind == ObsKind::FloatReg32 || kind == ObsKind::FloatReg64 ||
           kind == ObsKind::MemF32 || kind == ObsKind::MemF64;
}
} // namespace agent_routine

namespace {
QVector<Observation> observations(const QJsonObject &c) {
    QVector<Observation> explicitObs;
    QSet<QString> names;
    bool observesV0 = false;
    const auto obs = array(c, "observe");
    if (obs.size() > 256)
        throw Error("At most 256 observations are supported");
    for (const auto &v : obs) {
        const auto o = object(v, "observation");
        Observation x;
        x.name = o.value("name").toString();
        if (x.name == "v0")
            throw Error("v0 is built-in. Reference v0 in allowDifferences, expectOriginal or "
                        "expectCandidate without redeclaring it in observe.");
        if (x.name.isEmpty() || names.contains(x.name))
            throw Error("Observation names must be nonempty and unique");
        names.insert(x.name);
        if (o.contains("register")) {
            if (o.contains("address"))
                throw Error("Observation must select a register OR typed memory");
            const QString regStr = o.value("register").toString();
            const int fpr = floatReg(regStr);
            if (fpr >= 0) {
                const QString t = o.value("type").toString("f32");
                if (t == "f64" || t == "double") {
                    if ((fpr & 1) || fpr > 30)
                        throw Error("Double register observation requires an even FPR pair");
                    x.kind = ObsKind::FloatReg64;
                } else if (t == "u32") {
                    x.kind = ObsKind::FloatReg32; // Raw bits handled via type flag if desired, keep f32 numeric
                    x.size = 4;                   // sentinel for raw u32 FPR bits
                } else if (t == "f32" || t == "float") {
                    x.kind = ObsKind::FloatReg32;
                } else {
                    throw Error("Float register observation type must be f32, f64, or u32");
                }
                x.index = fpr;
            } else {
                if (o.contains("type"))
                    throw Error("Integer register observations do not take a memory type");
                x.kind = ObsKind::IntReg;
                x.index = reg(regStr);
                if (x.index == 2)
                    observesV0 = true;
            }
        } else {
            x.address = agentUInt32(o.value("address"), "observation.address");
            const auto type = o.value("type").toString();
            if (type == "u8") {
                x.kind = ObsKind::MemU8;
                x.size = 1;
            } else if (type == "u16") {
                x.kind = ObsKind::MemU16;
                x.size = 2;
            } else if (type == "u32") {
                x.kind = ObsKind::MemU32;
                x.size = 4;
            } else if (type == "f32" || type == "float") {
                x.kind = ObsKind::MemF32;
                x.size = 4;
            } else if (type == "f64" || type == "double") {
                x.kind = ObsKind::MemF64;
                x.size = 8;
            } else {
                throw Error(
                    "Memory observations require type u8, u16, u32, f32/float, or f64/double");
            }
            physical(x.address, x.size);
            if (x.address % std::min<quint32>(4, x.size))
                throw Error("Memory observations must be naturally aligned");
        }
        explicitObs.push_back(x);
    }
    QVector<Observation> result;
    result.reserve(explicitObs.size() + 1);
    if (!observesV0)
        result.push_back({"v0", ObsKind::IntReg, 2, 0, 0});
    for (const auto &item : explicitObs)
        result.push_back(item);
    return result;
}

QJsonObject expectations(const QJsonObject &c, const QString &key,
                         const QVector<Observation> &obs) {
    if (!c.contains(key))
        return {};
    const auto values = object(c.value(key), key);
    QJsonObject result;
    for (auto it = values.begin(); it != values.end(); ++it) {
        bool known = false;
        for (const auto &o : obs) {
            if (o.name != it.key())
                continue;
            known = true;
            if (o.isFloating() && !(o.kind == ObsKind::FloatReg32 && o.size == 4)) {
                bool ok = false;
                double d = 0;
                if (it.value().isDouble()) {
                    d = it.value().toDouble();
                    ok = std::isfinite(d);
                } else if (it.value().isString()) {
                    d = it.value().toString().trimmed().toDouble(&ok);
                    ok = ok && std::isfinite(d);
                }
                if (!ok)
                    throw Error("Expected float value must be a finite number: " + o.name);
                result.insert(it.key(), d);
            } else {
                const auto value = agentUInt32(it.value(), key + "." + it.key());
                if (o.size && o.size < 4 && quint64(value) >= (quint64(1) << (8 * o.size)))
                    throw Error("Expected value exceeds observation width: " + o.name);
                result.insert(it.key(), double(value));
            }
        }
        if (!known)
            throw Error("Expectation names an unknown observation: " + it.key());
    }
    return result;
}

bool observationValuesEqual(const Observation &o, const QJsonValue &a, const QJsonValue &b) {
    if (o.isFloating() && !(o.kind == ObsKind::FloatReg32 && o.size == 4)) {
        const double x = a.toDouble(), y = b.toDouble();
        const double scale = std::max({1.0, std::abs(x), std::abs(y)});
        return std::abs(x - y) <= 1e-5 * scale;
    }
    return a == b;
}
} // namespace

QJsonObject agentRoutineCheck(const Rom &original, const QString &library,
                              const QJsonObject &request, const Rom *builtCandidate,
                              const LinkedLayout *builtLayout, bool requireLayout) {
    const auto path = request.value("candidateRom").toString();
    const bool useBuild = request.value("useProjectBuild").toBool(false);
    if (path.isEmpty() && (!builtCandidate || (request.contains("useProjectBuild") && !useBuild)))
        throw Error("routine.check requires candidateRom (exported ROM path) or useProjectBuild:true");
    if (!path.isEmpty() && useBuild)
        throw Error("routine.check accepts candidateRom or useProjectBuild:true, not both");
    const Rom candidate = builtCandidate ? *builtCandidate : Rom::open(path);
    std::optional<LinkedLayout> external;
    if (builtCandidate && request.contains("candidateLayout"))
        throw Error("candidateLayout requires an external candidateRom");
    if (!builtCandidate) {
        const auto file = request.value("candidateLayout").toString(path + ".layout.json");
        if (request.contains("candidateLayout") || QFileInfo::exists(file)) {
            external = LinkedLayout::fromJson(QJsonDocument::fromJson(agentFileBytes(file)).object());
            builtLayout = &*external;
        } else if (requireLayout) {
            throw Error("Shiftable project requires candidateLayout or an adjacent .layout.json");
        }
    }
    if (builtLayout) validateShiftedRomImage(candidate.bytes(), *builtLayout);
    const auto entryObject = object(request.value("entry"), "entry");
    requireOwnerLayout(entryObject, original, "original");
    requireOwnerLayout(entryObject, candidate, "candidate");
    ImageMappings source{builtLayout, false}, target{builtLayout, true};
    const auto originalEntry = source.add(entryObject, library, true);
    const auto candidateEntry = target.add(entryObject, library, true);
    const auto maps = array(request, "mappings");
    if (maps.size() > 128)
        throw Error("At most 128 additional mappings are supported");
    for (const auto &v : maps) {
        const auto o = object(v, "mapping");
        const auto image = o.value("image").toString("both");
        if (image != "both" && image != "original" && image != "candidate")
            throw Error("mapping.image must be both, original or candidate");
        if (image != "candidate")
            requireOwnerLayout(o, original, "original");
        if (image != "original")
            requireOwnerLayout(o, candidate, "candidate");
        if (image != "candidate") source.add(o, library, false);
        if (image != "original") target.add(o, library, false);
    }
    const auto placements = array(request, "placements");
    if (placements.size() > 32)
        throw Error("At most 32 named placements are supported");
    for (const auto &pv : placements) {
        if (!pv.isString() || pv.toString().trimmed().isEmpty())
            throw Error("Each entry in placements must be a non-empty placement name");
        const QString pName = pv.toString().trimmed();
        source.place(pName, library, original);
        target.place(pName, library, candidate);
    }

    const auto cases = array(request, "cases", true);
    if (cases.isEmpty() || cases.size() > 64)
        throw Error("routine.check requires 1..64 named cases");
    const auto budget =
        request.contains("budget") ? agentUInt32(request.value("budget"), "budget") : 100000;
    if (!budget || budget > 1000000)
        throw Error("Instruction budget must be 1..1000000 per image and case");
    const quint32 globalStop =
        request.contains("stopAddress") ? agentUInt32(request.value("stopAddress"), "stopAddress") : 0;
    if (request.contains("stopAddress") && !globalStop)
        throw Error("stopAddress must be nonzero");
    if (globalStop & 3U)
        throw Error("stopAddress must be word-aligned");
    const bool strictIntegerOnly = request.value("strictIntegerOnly").toBool(false);
    const auto stubs = array(request, "stubs");
    if (stubs.size() > 128)
        throw Error("At most 128 explicit stubs are supported");
    const auto watchpointsSpec = array(request, "watchpoints");
    if (watchpointsSpec.size() > 64)
        throw Error("At most 64 watchpoints are supported");

    QJsonArray results;
    QSet<QString> caseNames;
    bool passed = true, conclusive = true;
    for (const auto &v : cases) {
        const auto c = object(v, "case");
        const auto name = c.value("name").toString();
        if (name.isEmpty() || caseNames.contains(name))
            throw Error("Cases require unique nonempty names");
        caseNames.insert(name);
        if (array(c, "memory").size() > 256)
            throw Error("At most 256 explicit memory regions are supported per case");
        const quint32 caseStop =
            c.contains("stopAddress") ? agentUInt32(c.value("stopAddress"), "case.stopAddress")
                                      : globalStop;
        if (c.contains("stopAddress") && !caseStop)
            throw Error("case.stopAddress must be nonzero");
        if (caseStop & 3U)
            throw Error("case.stopAddress must be word-aligned");
        const auto obs = observations(c);
        const auto expectOriginal = expectations(c, "expectOriginal", obs);
        const auto expectCandidate = expectations(c, "expectCandidate", obs);
        QSet<QString> allow;
        for (const auto &a : array(c, "allowDifferences")) {
            const auto key = a.toString();
            if (!expectOriginal.contains(key) || !expectCandidate.contains(key))
                throw Error("Allowed differences require original AND candidate expectations: " +
                            key);
            allow.insert(key);
        }
        QVector<Region> allowMemory;
        for (const auto &a : array(c, "allowMemoryDifferences")) {
            const auto o = object(a, "allowMemoryDifferences range");
            Region r;
            r.address = agentUInt32(o.value("address"), "allowed.address");
            r.size = agentUInt32(o.value("size"), "allowed.size");
            append(allowMemory, r);
        }
        const auto a = run(original, source, c, obs, stubs, watchpointsSpec,
                           originalEntry, caseStop, budget, strictIntegerOnly);
        const auto b = run(candidate, target, c, obs, stubs, watchpointsSpec,
                           candidateEntry, target.address(caseStop), budget, strictIntegerOnly);
        QJsonArray failures, differences;
        if (caseStop) {
            if (!a.report.value("stoppedAtAddress").toBool())
                failures.append("Original stopAddress was not reached: " + hex(caseStop));
            if (!b.report.value("stoppedAtAddress").toBool())
                failures.append("Candidate stopAddress was not reached: " + hex(target.address(caseStop)));
            if (!failures.isEmpty())
                conclusive = false;
        }
        bool ok = a.completed && b.completed;
        if (!ok) {
            conclusive = false;
            failures.append(
                "Execution incomplete: inspect each image's error; add real context or mappings");
        } else {
            for (const auto &o : obs) {
                const auto left = a.values.value(o.name), right = b.values.value(o.name);
                if (expectOriginal.contains(o.name) &&
                    !observationValuesEqual(o, left, expectOriginal.value(o.name)))
                    failures.append("Original expectation failed: " + o.name);
                if (expectCandidate.contains(o.name) &&
                    !observationValuesEqual(o, right, expectCandidate.value(o.name)))
                    failures.append("Candidate expectation failed: " + o.name);
                if (!observationValuesEqual(o, left, right)) {
                    const bool allowed = allow.contains(o.name);
                    differences.append(QJsonObject{{"name", o.name},
                                                   {"original", left},
                                                   {"candidate", right},
                                                   {"allowed", allowed}});
                    if (!allowed) {
                        if (o.name == "v0")
                            failures.append(
                                "Unexpected observation difference: v0 (v0 is auto-observed by "
                                "default; add \"v0\" to allowDifferences with expectOriginal and "
                                "expectCandidate)");
                        else
                            failures.append("Unexpected observation difference: " + o.name);
                    }
                }
            }
            if (a.calls != b.calls && !c.value("allowStubDifferences").toBool(false))
                failures.append("Explicit stub call sequence or arguments differ");
            quint32 totalDifferences = 0, unallowedBytes = 0, unobservedAllowedBytes = 0;
            QStringList unobservedAddresses;
            for (const auto &m : array(c, "memory")) {
                const auto o = m.toObject();
                if (!o.value("writable").toBool(false))
                    continue;
                const auto address = agentUInt32(o.value("address"), "memory.address");
                const auto data = bytes(o);
                const auto p = physical(address, quint32(data.size()));
                const auto qCandidate = physical(target.address(address), quint32(data.size()));
                for (qsizetype i = 0; i < data.size(); ++i) {
                    if (a.finalMemory[p + i] == b.finalMemory[qCandidate + i])
                        continue;
                    ++totalDifferences;
                    const auto at = p + quint32(i);
                    bool inAllowRange = false, expected = false;
                    for (const auto &r : allowMemory) {
                        const auto q = r.address & 0x1fffffff;
                        inAllowRange |= at >= q && quint64(at) < quint64(q) + r.size;
                    }
                    for (const auto &ob : obs) {
                        if (ob.kind == ObsKind::IntReg || ob.kind == ObsKind::FloatReg32 ||
                            ob.kind == ObsKind::FloatReg64)
                            continue;
                        const auto q = ob.address & 0x1fffffff;
                        expected |= ob.size && at >= q && quint64(at) < quint64(q) + ob.size &&
                                    allow.contains(ob.name) && expectOriginal.contains(ob.name) &&
                                    expectCandidate.contains(ob.name);
                    }
                    const bool allowed = inAllowRange && expected;
                    if (!inAllowRange) {
                        ++unallowedBytes;
                    } else if (!expected) {
                        ++unobservedAllowedBytes;
                        if (unobservedAddresses.size() < 8)
                            unobservedAddresses.append(hex(address + quint32(i)));
                    }
                    if (totalDifferences <= 128)
                        differences.append(QJsonObject{{"address", hex(address + quint32(i))},
                                                       {"original", quint8(a.finalMemory[p + i])},
                                                       {"candidate", quint8(b.finalMemory[qCandidate + i])},
                                                       {"allowed", allowed}});
                }
            }
            if (totalDifferences > 128)
                differences.append(
                    QJsonObject{{"omittedMemoryDifferences", double(totalDifferences - 128)}});
            if (unallowedBytes)
                failures.append(
                    QString("Unexpected differences in %1 declared writable memory bytes")
                        .arg(unallowedBytes));
            if (unobservedAllowedBytes)
                failures.append(
                    QString("Writable memory differences in %1 bytes inside allowMemoryDifferences "
                            "(%2) also require a covering typed memory entry in observe listed in "
                            "allowDifferences, expectOriginal, and expectCandidate")
                        .arg(unobservedAllowedBytes)
                        .arg(unobservedAddresses.join(", ")));
            ok = failures.isEmpty();
        }
        passed &= ok;
        results.append(QJsonObject{{"name", name},
                                   {"passed", ok},
                                   {"original", a.report},
                                   {"candidate", b.report},
                                   {"differences", differences},
                                   {"failures", failures}});
    }
    return {{"operation", "routine.check"},
            {"passed", passed},
            {"conclusive", conclusive},
            {"originalRom", original.sourcePath()},
            {"candidateRom", candidate.sourcePath()},
            {"originalNormalizedSha256", QString::fromLatin1(original.sha256Hex())},
            {"candidateNormalizedSha256", QString::fromLatin1(candidate.sha256Hex())},
            {"entryAddress", hex(originalEntry)},
            {"candidateEntryAddress", hex(candidateEntry)},
            {"budgetPerCall", double(budget)},
            {"cases", results},
            {"scope",
             "Controlled routine fixtures only; not console/gameplay verification. "
             "Unspecified integer/FP registers and HI/LO start at zero. Single and double "
             "COP1/FPU instructions are supported (callee-saved f20..f31 checked on full return). "
             "A zero-filled 64 KiB stack is at 0x807e0000; sp=0x807eff00; stackArguments initialize "
             "the fifth and following integer arguments at sp+16. Other RAM must be declared or "
             "mounted via mappings/placements (including \"expansionPak\" and \"classRuntime\"). "
             "Stubs intercept calls (including inside mounted read-only placements) and their calls "
             "must agree unless allowStubDifferences:true."}};
}

QJsonObject agentRoutineCheckSchema() {
    const auto request = QJsonDocument::fromJson(R"json({
      "$schema":"https://json-schema.org/draft/2020-12/schema", "type":"object",
      "additionalProperties":false, "required":["op","entry","cases"],
      "oneOf":[{"required":["candidateRom"]},
               {"required":["useProjectBuild"],"properties":{"useProjectBuild":{"const":true}}}],
      "$defs":{
        "uint32":{"format":"intOrHex","minimum":0,"maximum":4294967295,"oneOf":[{"type":"integer"},
          {"type":"string","pattern":"^(0[xX][0-9a-fA-F]+|[0-9]+)$"}]},
        "numOrHex":{"oneOf":[{"type":"number"},
          {"type":"string","pattern":"^-?(0[xX][0-9a-fA-F]+|[0-9]+(\\.[0-9]+)?)$"}]},
        "range":{"type":"object","additionalProperties":false,"required":["address","size"],"properties":{
          "address":{"$ref":"#/$defs/uint32"},"size":{"$ref":"#/$defs/uint32"}}},
        "mapping":{"type":"object","additionalProperties":false,"oneOf":[{"required":["owner"]},{"required":["symbol"]},
          {"required":["offset","address","size"]}],"properties":{
          "owner":{"type":"string","minLength":1},"symbol":{"type":"string","minLength":1},
          "offset":{"$ref":"#/$defs/uint32"},"address":{"$ref":"#/$defs/uint32"},
          "size":{"$ref":"#/$defs/uint32"},"executable":{"type":"boolean"},
          "image":{"enum":["both","original","candidate"]}}},
        "memory":{"type":"object","additionalProperties":false,"required":["address"],"oneOf":[{"required":["hex"]},
          {"required":["size"]}],"properties":{"address":{"$ref":"#/$defs/uint32"},
          "hex":{"type":"string","minLength":2,"maxLength":2097152,"pattern":"^([0-9a-fA-F]{2})+$"},
          "size":{"$ref":"#/$defs/uint32"},"writable":{"type":"boolean"}}},
        "values":{"type":"object","additionalProperties":{"$ref":"#/$defs/uint32"}},
        "floatValues":{"type":"object","additionalProperties":{"$ref":"#/$defs/numOrHex"}},
        "observation":{"type":"object","additionalProperties":false,"required":["name"],"oneOf":[{"required":["register"]},
          {"required":["address","type"]}],"properties":{"name":{"type":"string","minLength":1,"not":{"const":"v0"}},
          "register":{"type":"string"},"address":{"$ref":"#/$defs/uint32"},
          "type":{"enum":["u8","u16","u32","f32","f64","float","double"]}}},
        "case":{"type":"object","additionalProperties":false,"required":["name"],"properties":{
          "name":{"type":"string","minLength":1},"registers":{"$ref":"#/$defs/values"},
          "floatRegisters":{"$ref":"#/$defs/floatValues"},
          "stackArguments":{"type":"array","maxItems":32,"items":{"$ref":"#/$defs/uint32"}},
          "stopAddress":{"$ref":"#/$defs/uint32"},
          "allowStubDifferences":{"type":"boolean"},
          "memory":{"type":"array","maxItems":256,"items":{"$ref":"#/$defs/memory"}},
          "observe":{"type":"array","maxItems":256,"items":{"$ref":"#/$defs/observation"}},
          "expectOriginal":{"$ref":"#/$defs/floatValues"},
          "expectCandidate":{"$ref":"#/$defs/floatValues"},
          "allowDifferences":{"type":"array","items":{"type":"string"}},
          "allowMemoryDifferences":{"type":"array","items":{"$ref":"#/$defs/range"}}}},
        "stub":{"type":"object","additionalProperties":false,"required":["address"],"properties":{
          "address":{"$ref":"#/$defs/uint32"},"name":{"type":"string"},
          "registers":{"$ref":"#/$defs/values"},
          "floatRegisters":{"$ref":"#/$defs/floatValues"},
          "writes":{"type":"array","maxItems":128,"items":{"$ref":"#/$defs/memory"}}}},
        "watchpoint":{"type":"object","additionalProperties":false,"required":["address"],"properties":{
          "address":{"$ref":"#/$defs/uint32"},"name":{"type":"string"},
          "registers":{"type":"array","items":{"type":"string"}}}}
      },
      "properties":{"op":{"const":"routine.check"},"candidateRom":{"type":"string","minLength":1},
        "candidateLayout":{"type":"string","minLength":1},
        "useProjectBuild":{"type":"boolean"},"strictIntegerOnly":{"type":"boolean"},
        "stopAddress":{"$ref":"#/$defs/uint32"},
        "placements":{"type":"array","maxItems":32,"items":{"type":"string"}},
        "entry":{"$ref":"#/$defs/mapping"},"mappings":{"type":"array","maxItems":128,
          "items":{"$ref":"#/$defs/mapping"}},"budget":{"type":"integer","minimum":1,"maximum":1000000},
        "cases":{"type":"array","minItems":1,"maxItems":64,"items":{"$ref":"#/$defs/case"}},
        "stubs":{"type":"array","maxItems":128,"items":{"$ref":"#/$defs/stub"}},
        "watchpoints":{"type":"array","maxItems":64,"items":{"$ref":"#/$defs/watchpoint"}}}
    })json")
                             .object();
    const auto response = QJsonDocument::fromJson(R"json({
      "type":"object","required":["operation","passed","conclusive","cases","scope"],
      "$defs":{"run":{"type":"object","required":["completed","guestInstructionAttempts",
        "lastAttemptedPc","observations","stubCalls"],"properties":{
        "completed":{"type":"boolean"},"stoppedAtAddress":{"type":"boolean"},
        "guestInstructionAttempts":{"type":"integer","minimum":0},
        "lastAttemptedPc":{"type":"string"},"error":{"type":"string"},
        "lastInstruction":{"type":"string"},"observations":{"type":"object"},
        "clobberedPreservedRegisters":{"type":"array","items":{"type":"string"}},
        "stubbedMountedAddresses":{"type":"array","items":{"type":"string"}},
        "watchpointHits":{"type":"array","items":{"type":"object"}},
        "stubCalls":{"type":"array","items":{"type":"object"}}}}},
      "properties":{"operation":{"const":"routine.check"},"passed":{"type":"boolean"},
        "conclusive":{"type":"boolean"},"originalRom":{"type":"string"},
        "candidateRom":{"type":"string"},"originalNormalizedSha256":{"type":"string"},
        "candidateNormalizedSha256":{"type":"string"},"entryAddress":{"type":"string"},
        "candidateEntryAddress":{"type":"string"},"budgetPerCall":{"type":"integer"},"scope":{"type":"string"},
        "cases":{"type":"array","items":{"type":"object","required":["name","passed",
          "original","candidate","differences","failures"],"properties":{
          "name":{"type":"string"},"passed":{"type":"boolean"},
          "original":{"$ref":"#/$defs/run"},"candidate":{"$ref":"#/$defs/run"},
          "differences":{"type":"array"},"failures":{"type":"array","items":{"type":"string"}}}}}}
    })json")
                              .object();
    const auto sample = QJsonDocument::fromJson(R"json({
      "op":"routine.check", "useProjectBuild":true,
      "entry":{"symbol":"battle_set_result_phase"},
      "cases":[{"name":"start-phase-four","registers":{"a0":4},
        "memory":[{"address":"0x801ce8bc","hex":"80020000"},
                  {"address":"0x80026044","hex":"0000000000000019","writable":true}],
        "observe":[{"name":"phase","address":"0x80026044","type":"u8"},
                   {"name":"timer","address":"0x80026048","type":"u32"}],
        "expectOriginal":{"phase":4,"timer":0},"expectCandidate":{"phase":4,"timer":0}}]
    })json")
                            .object();
    return {
        {"operation", "routine.check"},
        {"readOnly", true},
        {"request", request},
        {"response", response},
        {"example", sample},
        {"notes",
         QJsonObject{
             {"entry",
              "{owner|symbol: accepted C function (including multi-part .rodata owners) or "
              "indexed US Rev 0 ASM function} OR {offset,address,size}."},
             {"placements",
              "Optional array of named ROM placements from rom-index.json (e.g. "
              "\"cold-boot-loader-00040e80\", \"descriptor 10\", \"resource-loader-00213b10\") "
              "plus \"expansionPak\" (mounts 0x80500000+ User Expansion Pak payload + .bss) and "
              "\"classRuntime\". Automatically coalesces overlaps with entry/mappings."},
             {"fpu",
              "MIPS III COP1 single/double FPU instructions are enabled by default (pass "
              "strictIntegerOnly:true to reject FPU). Supply floatRegisters:{f12:1.5} and "
              "observe {name,register:\"f0\"} or {name,address,type:\"f32\"|\"f64\"}."},
             {"stubs",
              "Optional [{address,name,registers:{v0,v1},floatRegisters:{f0,f1},writes:[...]}]. "
              "Can intercept callees inside mounted read-only placements without overlap errors."},
             {"stopAddress",
              "Both images must reach the requested nonzero, word-aligned address before return."},
             {"candidate", "Use useProjectBuild:true or supply candidateRom. A shifted export needs "
                           "candidateLayout or the adjacent <rom>.layout.json file."},
             {"observations",
              "v0 is built-in. Use it in allowDifferences, expectOriginal and expectCandidate "
              "without redeclaring it in observe. An explicit alias for register v0 uses that name. "
              "Allowing differing writable memory "
              "bytes requires BOTH an allowMemoryDifferences [{address,size}] range AND a covering "
              "typed memory entry in observe listed in allowDifferences, expectOriginal, and "
              "expectCandidate."}}}};
}
} // namespace lordly
