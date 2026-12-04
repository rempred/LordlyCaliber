#include "app/agent_routine_check.h"
#include "engine/effect_machine.h"
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>
#include <bit>
#include <cmath>
#include <limits>

namespace lordly {
namespace {
constexpr quint32 memorySize = 8 * 1024 * 1024;
constexpr quint32 stackAddress = 0x807e0000, stackSize = 0x10000;
const QStringList registerNames = {"zero", "at", "v0", "v1", "a0", "a1", "a2", "a3",
                                   "t0",   "t1", "t2", "t3", "t4", "t5", "t6", "t7",
                                   "s0",   "s1", "s2", "s3", "s4", "s5", "s6", "s7",
                                   "t8",   "t9", "k0", "k1", "gp", "sp", "fp", "ra"};
QString hex(quint32 n) {
    return QString("0x%1").arg(n, 8, 16, QChar('0'));
}
quint32 integer(const QJsonValue &v, const QString &label) {
    bool ok = false;
    quint64 n = 0;
    if (v.isString()) {
        const auto s = v.toString();
        n = s.toULongLong(&ok, s.startsWith("0x", Qt::CaseInsensitive) ? 16 : 10);
    } else if (v.isDouble()) {
        const auto d = v.toDouble();
        ok = std::isfinite(d) && d >= 0 && d <= std::numeric_limits<quint32>::max() &&
             std::floor(d) == d;
        if (ok)
            n = quint64(d);
    }
    if (!ok || n > std::numeric_limits<quint32>::max())
        throw Error(label + " must be a uint32 number or decimal/0x string");
    return quint32(n);
}
QJsonArray array(const QJsonObject &o, const QString &key, bool required = false) {
    if (!o.contains(key) && !required)
        return {};
    if (!o.value(key).isArray())
        throw Error(key + " must be an array");
    return o.value(key).toArray();
}
QJsonObject object(const QJsonValue &v, const QString &label) {
    if (!v.isObject())
        throw Error(label + " must be an object");
    return v.toObject();
}
quint32 physical(quint32 address, quint32 size) {
    const auto p = address & 0x1fffffff;
    if (!((address < memorySize) || (address >= 0x80000000 && address < 0x80800000) ||
          (address >= 0xa0000000 && address < 0xa0800000)) ||
        p < 0x400 || !size || quint64(p) + size > memorySize)
        throw Error("Fixture range is outside supported RDRAM: " + hex(address));
    return p;
}
int reg(const QString &name) {
    const int r = registerNames.indexOf(name);
    if (r < 0)
        throw Error("Unknown integer register: " + name + "; use o32 names (v0, a0, sp, ...)");
    return r;
}
struct Region {
    quint32 address = 0, size = 0, offset = 0;
    bool writable = false, executable = false, stack = false;
    QByteArray bytes;
};
bool overlaps(const Region &a, const Region &b) {
    const auto p = a.address & 0x1fffffff, q = b.address & 0x1fffffff;
    return quint64(p) < quint64(q) + b.size && quint64(q) < quint64(p) + a.size;
}
void append(QVector<Region> &regions, Region r) {
    physical(r.address, r.size);
    for (const auto &other : regions)
        if (overlaps(r, other))
            throw Error("Overlapping fixture regions at " + hex(r.address) + " and " +
                        hex(other.address));
    regions.push_back(std::move(r));
}
QByteArray bytes(const QJsonObject &o) {
    if (o.contains("hex")) {
        if (!o.value("hex").isString() || o.contains("size"))
            throw Error("Memory requires either hex bytes or an explicit zero-filled size");
        const auto s = o.value("hex").toString().toLatin1();
        if (s.isEmpty() || s.size() % 2 || s.size() > 2 * 1024 * 1024)
            throw Error("Memory hex must contain 1..1048576 complete bytes without separators");
        for (const char c : s)
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')))
                throw Error("Memory hex contains a non-hexadecimal character");
        return QByteArray::fromHex(s);
    }
    const auto size = integer(o.value("size"), "memory.size");
    if (!size || size > 1024 * 1024)
        throw Error("Explicit zero-filled memory size must be 1..1048576");
    return QByteArray(size, 0);
}
QVector<Region> mapping(const QJsonObject &o, const QString &library, bool entry) {
    if (o.contains("owner")) {
        QFile f(QDir(library).filePath("game/accepted/rom-owners.json"));
        if (!f.open(QIODevice::ReadOnly))
            throw Error("Cannot read bundled accepted ROM owner catalog: " + f.fileName());
        const auto doc = QJsonDocument::fromJson(f.readAll());
        if (!doc.isObject())
            throw Error("Invalid accepted ROM owner catalog");
        const auto owner = o.value("owner").toString();
        QJsonObject found;
        for (const auto &v : doc.object().value("sources").toArray()) {
            const auto s = v.toObject();
            bool targetMatch = s.value("name").toString().compare(owner, Qt::CaseInsensitive) == 0;
            if (!targetMatch) {
                for (const auto &tv : s.value("targets").toArray())
                    targetMatch |= tv.toString().compare(owner, Qt::CaseInsensitive) == 0;
            }
            if (targetMatch) {
                if (!found.isEmpty())
                    throw Error("Owner lookup is ambiguous: " + owner);
                found = s;
            }
        }
        if (found.isEmpty())
            throw Error("Unknown accepted owner: " + owner);
        if (entry && (found.value("targets").toArray().size() != 1 ||
                      found.value("targets").toArray().first().toString().compare(
                          owner, Qt::CaseInsensitive) != 0))
            throw Error("Entry owner has multiple targets; specify explicit entry mapping");
        QVector<Region> result;
        for (const auto &v : found.value("parts").toArray()) {
            const auto part = v.toObject();
            Region r;
            r.address = integer(part.value("address"), "owner.address");
            r.offset = integer(part.value("start"), "owner.start");
            r.size = integer(part.value("size"), "owner.size");
            r.executable = part.value("code").toInt() != 0;
            result.push_back(r);
        }
        if (entry && (result.size() != 1 || !result.first().executable))
            throw Error("Entry owner has multiple parts; specify explicit entry and mappings");
        return result;
    }
    Region r;
    r.address = integer(o.value("address"), "mapping.address");
    r.offset = integer(o.value("offset"), "mapping.offset (normalized z64 ROM)");
    r.size = integer(o.value("size"), "mapping.size");
    r.executable = entry || o.value("executable").toBool(false);
    if (!r.size || r.size > 4 * 1024 * 1024)
        throw Error("ROM mapping size must be 1..4194304");
    if (r.executable && ((r.address | r.offset | r.size) & 3))
        throw Error("Executable mappings must be word aligned");
    return {r};
}
void requireOwnerLayout(const QJsonObject &mapping, const Rom &rom, const QString &image) {
    if (!mapping.contains("owner"))
        return;
    try {
        rom.requireSupported();
        if (rom.revision() != 0)
            throw Error("Bundled owner mappings describe US revision 0 only");
    } catch (const Error &e) {
        throw Error(QString("Implicit owner mapping is unavailable for the %1 ROM: %2. "
                            "Use verified explicit offset/address/size mappings for other layouts.")
                        .arg(image, QString::fromUtf8(e.what())));
    }
}
struct Observation {
    QString name;
    int index = -1;
    quint32 address = 0, size = 0;
};
QVector<Observation> observations(const QJsonObject &c) {
    QVector<Observation> result = {{"v0", 2, 0, 0}};
    QSet<QString> names = {"v0"};
    const auto obs = array(c, "observe");
    if (obs.size() > 256)
        throw Error("At most 256 observations are supported");
    for (const auto &v : obs) {
        const auto o = object(v, "observation");
        Observation x;
        x.name = o.value("name").toString();
        if (x.name.isEmpty() || names.contains(x.name))
            throw Error("Observation names must be nonempty and unique; v0 is built in");
        names.insert(x.name);
        if (o.contains("register")) {
            if (o.contains("address") || o.contains("type"))
                throw Error("Observation must select a register OR typed memory");
            x.index = reg(o.value("register").toString());
        } else {
            x.address = integer(o.value("address"), "observation.address");
            const auto type = o.value("type").toString();
            x.size = type == "u8" ? 1 : type == "u16" ? 2 : type == "u32" ? 4 : 0;
            if (!x.size)
                throw Error("Memory observations require type u8, u16 or u32 (big endian)");
            physical(x.address, x.size);
            if (x.address % x.size)
                throw Error("Memory observations must be naturally aligned");
        }
        result.push_back(x);
    }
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
        for (const auto &o : obs)
            if (o.name == it.key()) {
                const auto value = integer(it.value(), key + "." + it.key());
                if (o.size && quint64(value) >= (quint64(1) << (8 * o.size)))
                    throw Error("Expected value exceeds observation width: " + o.name);
                result.insert(it.key(), double(value));
                known = true;
            }
        if (!known)
            throw Error("Expectation names an unknown observation: " + it.key());
    }
    return result;
}
struct Run {
    bool completed = false;
    QJsonObject report, values;
    QByteArray finalMemory;
    QJsonArray calls;
};
Run run(const Rom &rom, const QVector<Region> &romRegions, const QJsonObject &c,
        const QVector<Observation> &obs, const QJsonArray &stubs, quint32 entry, quint32 budget) {
    EffectMachine machine;
    Run result;
    quint32 instructionAttempts = 0;
    QVector<Region> regions;
    try {
        for (auto r : romRegions) {
            if (quint64(r.offset) + r.size > quint64(rom.bytes().size()))
                throw Error("ROM mapping extends beyond this image at " + hex(r.offset));
            r.bytes = rom.bytes().mid(r.offset, r.size);
            append(regions, r);
        }
        for (const auto &v : array(c, "memory")) {
            const auto o = object(v, "memory region");
            Region r;
            r.address = integer(o.value("address"), "memory.address");
            r.bytes = bytes(o);
            r.size = quint32(r.bytes.size());
            r.writable = o.value("writable").toBool(false);
            append(regions, std::move(r));
        }
        Region stack;
        stack.address = stackAddress;
        stack.size = stackSize;
        stack.bytes = QByteArray(stackSize, 0);
        stack.writable = stack.stack = true;
        const auto stackArguments = array(c, "stackArguments");
        if (stackArguments.size() > 32)
            throw Error("At most 32 integer stack arguments are supported");
        for (qsizetype i = 0; i < stackArguments.size(); ++i)
            put32(stack.bytes, stackSize - 0x100 + 16 + 4 * i,
                  integer(stackArguments[i], "stackArguments"));
        append(regions, std::move(stack));
        for (const auto &r : regions)
            machine.mount(r.address, r.bytes, r.executable);
        machine.registers[29] = stackAddress + stackSize - 0x100;
        const auto initialRegisters =
            c.contains("registers") ? object(c.value("registers"), "registers") : QJsonObject{};
        for (auto it = initialRegisters.begin(); it != initialRegisters.end(); ++it) {
            const auto r = reg(it.key());
            if (r == 0 || r == 31 || r == 29)
                throw Error("zero, ra and sp are controlled by the fixture runner");
            machine.registers[r] = integer(it.value(), "registers." + it.key());
        }
        const auto before = machine.registers;
        machine.memoryGuard([&](quint32 address, quint32 size, bool write) {
            const auto p = physical(address, size);
            if (size > 1 && address % size)
                throw Error("Unaligned memory access: " + hex(address));
            for (const auto &r : regions) {
                const auto q = r.address & 0x1fffffff;
                if (p >= q && quint64(p) + size <= quint64(q) + r.size) {
                    if (!write || r.writable)
                        return;
                    throw Error("Write to read-only fixture memory: " + hex(address));
                }
            }
            throw Error(QString("Undeclared %1 context at %2 (%3 bytes)")
                            .arg(write ? "write" : "read", hex(address))
                            .arg(size));
        });
        quint32 delaySlot = 0;
        machine.instructionGuard([&](quint32 pc, quint32 instruction) {
            ++instructionAttempts;
            const int op = instruction >> 26, fn = instruction & 63;
            const int rs = (instruction >> 21) & 31, rt = (instruction >> 16) & 31;
            const bool control = op == 1 || (op >= 2 && op <= 7) || (op >= 20 && op <= 23) ||
                                 (op == 0 && (fn == 8 || fn == 9));
            if (pc == delaySlot && control)
                throw Error("Unsupported branch in a delay slot");
            delaySlot = control ? pc + 4 : 0;
            if (op == 17 || op == 49 || op == 53 || op == 57 || op == 61)
                throw Error("FPU instructions require console validation; unsupported in strict "
                            "routine checks");
            if (op == 0 && (fn == 26 || fn == 27) && machine.registers[rt] == 0)
                throw Error("Division by zero is unsupported in strict routine checks");
            if (op == 8 || (op == 0 && (fn == 32 || fn == 34))) {
                const auto left = qint64(std::bit_cast<qint32>(machine.registers[rs]));
                const auto right = op == 8 ? qint64(qint16(instruction & 65535))
                                           : qint64(std::bit_cast<qint32>(machine.registers[rt]));
                const auto value = op == 0 && fn == 34 ? left - right : left + right;
                if (value < std::numeric_limits<qint32>::min() ||
                    value > std::numeric_limits<qint32>::max())
                    throw Error("Signed arithmetic overflow trap requires console context");
            }
        });
        QSet<quint32> serviceAddresses;
        for (const auto &v : stubs) {
            const auto s = object(v, "stub");
            const auto address = integer(s.value("address"), "stub.address");
            physical(address, 4);
            if (address % 4 || serviceAddresses.contains(address))
                throw Error("Stub addresses must be aligned and unique");
            serviceAddresses.insert(address);
            // Stubbing mounted code would silently skip real behavior.
            for (const auto &r : regions)
                if (overlaps(r, Region{address, 4}))
                    throw Error("Stub overlaps mounted memory at " + hex(address));
            const auto returns = s.contains("registers")
                                     ? object(s.value("registers"), "stub.registers")
                                     : QJsonObject{};
            const auto writes = array(s, "writes");
            if (writes.size() > 128)
                throw Error("At most 128 writes are supported per stub");
            qsizetype stubBytes = 0;
            for (const auto &w : writes)
                stubBytes += bytes(object(w, "stub write")).size();
            if (stubBytes > 4096)
                throw Error("At most 4096 fixed bytes may be written per stub invocation");
            machine.service(address, [&, s, address, returns, writes]() {
                if (result.calls.size() >= 4096)
                    throw Error("Stub-call trace limit (4096) exceeded");
                QJsonArray args;
                for (int r = 4; r <= 7; ++r)
                    args.append(double(machine.registers[r]));
                result.calls.append(QJsonObject{{"name", s.value("name").toString(hex(address))},
                                                {"address", hex(address)},
                                                {"arguments", args}});
                for (auto it = returns.begin(); it != returns.end(); ++it) {
                    const int r = reg(it.key());
                    if (r != 2 && r != 3)
                        throw Error("Stubs may supply v0/v1 only");
                    machine.registers[r] = integer(it.value(), "stub.registers." + it.key());
                }
                for (const auto &w : writes) {
                    const auto o = object(w, "stub write");
                    const auto a = integer(o.value("address"), "stub.write.address");
                    const auto data = bytes(o);
                    for (qsizetype i = 0; i < data.size(); ++i)
                        machine.byte(a + quint32(i), quint8(data[i]));
                }
            });
        }
        machine.call(entry, budget);
        QJsonArray abiErrors;
        for (int r = 16; r <= 23; ++r)
            if (machine.registers[r] != before[r])
                abiErrors.append(registerNames[r]);
        for (int r : {28, 29, 30})
            if (machine.registers[r] != before[r])
                abiErrors.append(registerNames[r]);
        result.report.insert("clobberedPreservedRegisters", abiErrors);
        if (!abiErrors.isEmpty())
            throw Error("Routine did not preserve its o32 callee-saved registers");
        for (const auto &o : obs) {
            const auto value = o.index >= 0  ? machine.registers[o.index]
                               : o.size == 1 ? machine.byte(o.address)
                               : o.size == 2 ? machine.half(o.address)
                                             : machine.word(o.address);
            result.values.insert(o.name, double(value));
        }
        result.completed = true;
    } catch (const Error &e) {
        result.report.insert("error", QString::fromUtf8(e.what()));
        result.report.insert("lastInstruction", hex(machine.lastInstruction()));
    }
    result.finalMemory = machine.memory;
    result.report.insert("completed", result.completed);
    result.report.insert("guestInstructionAttempts", double(instructionAttempts));
    result.report.insert("lastAttemptedPc", hex(machine.lastInstruction()));
    result.report.insert("observations", result.values);
    result.report.insert("stubCalls", result.calls);
    return result;
}
} // namespace

QJsonObject agentRoutineCheck(const Rom &original, const QString &library,
                              const QJsonObject &request, const Rom *builtCandidate) {
    const auto path = request.value("candidateRom").toString();
    const bool useBuild = request.value("useProjectBuild").toBool(false);
    if (path.isEmpty() && !builtCandidate)
        throw Error("routine.check requires candidateRom (exported ROM path) or useProjectBuild:true");
    if (!path.isEmpty() && useBuild)
        throw Error("routine.check accepts candidateRom or useProjectBuild:true, not both");
    const Rom candidate = builtCandidate ? *builtCandidate : Rom::open(path);
    const auto entryObject = object(request.value("entry"), "entry");
    requireOwnerLayout(entryObject, original, "original");
    requireOwnerLayout(entryObject, candidate, "candidate");
    const auto entry = mapping(entryObject, library, true);
    QVector<Region> originalRegions, candidateRegions;
    for (const auto &r : entry) {
        append(originalRegions, r);
        append(candidateRegions, r);
    }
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
        for (const auto &r : mapping(o, library, false)) {
            if (image != "candidate")
                append(originalRegions, r);
            if (image != "original")
                append(candidateRegions, r);
        }
    }
    const auto cases = array(request, "cases", true);
    if (cases.isEmpty() || cases.size() > 64)
        throw Error("routine.check requires 1..64 named cases");
    const auto budget =
        request.contains("budget") ? integer(request.value("budget"), "budget") : 100000;
    if (!budget || budget > 1000000)
        throw Error("Instruction budget must be 1..1000000 per image and case");
    const auto stubs = array(request, "stubs");
    if (stubs.size() > 128)
        throw Error("At most 128 explicit stubs are supported");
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
            r.address = integer(o.value("address"), "allowed.address");
            r.size = integer(o.value("size"), "allowed.size");
            append(allowMemory, r);
        }
        const auto a = run(original, originalRegions, c, obs, stubs, entry.first().address, budget);
        const auto b =
            run(candidate, candidateRegions, c, obs, stubs, entry.first().address, budget);
        QJsonArray failures, differences;
        bool ok = a.completed && b.completed;
        if (!ok) {
            conclusive = false;
            failures.append(
                "Execution incomplete: inspect each image's error; add real context or mappings");
        } else {
            for (const auto &o : obs) {
                const auto left = a.values.value(o.name), right = b.values.value(o.name);
                if (expectOriginal.contains(o.name) && left != expectOriginal.value(o.name))
                    failures.append("Original expectation failed: " + o.name);
                if (expectCandidate.contains(o.name) && right != expectCandidate.value(o.name))
                    failures.append("Candidate expectation failed: " + o.name);
                if (left != right) {
                    const bool allowed = allow.contains(o.name);
                    differences.append(QJsonObject{{"name", o.name},
                                                   {"original", left},
                                                   {"candidate", right},
                                                   {"allowed", allowed}});
                    if (!allowed)
                        failures.append("Unexpected observation difference: " + o.name);
                }
            }
            if (a.calls != b.calls)
                failures.append("Explicit stub call sequence or arguments differ");
            quint32 totalDifferences = 0, unexpectedBytes = 0;
            for (const auto &m : array(c, "memory")) {
                const auto o = m.toObject();
                if (!o.value("writable").toBool(false))
                    continue;
                const auto address = integer(o.value("address"), "memory.address");
                const auto data = bytes(o);
                const auto p = physical(address, quint32(data.size()));
                for (qsizetype i = 0; i < data.size(); ++i) {
                    if (a.finalMemory[p + i] == b.finalMemory[p + i])
                        continue;
                    ++totalDifferences;
                    const auto at = p + quint32(i);
                    bool inAllowRange = false, expected = false;
                    for (const auto &r : allowMemory) {
                        const auto q = r.address & 0x1fffffff;
                        inAllowRange |= at >= q && quint64(at) < quint64(q) + r.size;
                    }
                    for (const auto &ob : obs) {
                        const auto q = ob.address & 0x1fffffff;
                        expected |= ob.size && at >= q && quint64(at) < quint64(q) + ob.size &&
                                    allow.contains(ob.name) && expectOriginal.contains(ob.name) &&
                                    expectCandidate.contains(ob.name);
                    }
                    const bool allowed = inAllowRange && expected;
                    unexpectedBytes += !allowed;
                    if (totalDifferences <= 128)
                        differences.append(QJsonObject{{"address", hex(address + quint32(i))},
                                                       {"original", quint8(a.finalMemory[p + i])},
                                                       {"candidate", quint8(b.finalMemory[p + i])},
                                                       {"allowed", allowed}});
                }
            }
            if (totalDifferences > 128)
                differences.append(
                    QJsonObject{{"omittedMemoryDifferences", double(totalDifferences - 128)}});
            if (unexpectedBytes)
                failures.append(
                    QString("Unexpected differences in %1 declared writable memory bytes")
                        .arg(unexpectedBytes));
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
            {"originalNormalizedSha256", QString::fromLatin1(sha256(original.bytes()))},
            {"candidateNormalizedSha256", QString::fromLatin1(sha256(candidate.bytes()))},
            {"entryAddress", hex(entry.first().address)},
            {"budgetPerCall", double(budget)},
            {"cases", results},
            {"scope",
             "Controlled routine fixtures only; not console/gameplay verification. "
             "Unspecified integer/FP registers and HI/LO start at zero. A zero-filled "
             "64 KiB stack is at 0x807e0000; sp=0x807eff00; stackArguments initialize "
             "the fifth and following integer arguments at sp+16. Other RAM must be declared. "
             "Stubs replace behavior explicitly and their calls must agree. Stack contents "
             "and caller-saved registers other than v0 are not compared unless observed. "
             "No devices, OS, interrupts, cycle timing or 64-bit CPU state. FPU, signed "
             "overflow traps, division by zero and branches in delay slots are rejected."}};
}

QJsonObject agentRoutineCheckSchema() {
    const auto request = QJsonDocument::fromJson(R"json({
      "$schema":"https://json-schema.org/draft/2020-12/schema", "type":"object",
      "required":["op","entry","cases"],
      "oneOf":[{"required":["candidateRom"]},{"required":["useProjectBuild"]}],
      "$defs":{
        "uint32":{"oneOf":[{"type":"integer","minimum":0,"maximum":4294967295},
          {"type":"string","pattern":"^(0[xX][0-9a-fA-F]+|[0-9]+)$"}]},
        "range":{"type":"object","required":["address","size"],"properties":{
          "address":{"$ref":"#/$defs/uint32"},"size":{"$ref":"#/$defs/uint32"}}},
        "mapping":{"type":"object","oneOf":[{"required":["owner"]},
          {"required":["offset","address","size"]}],"properties":{
          "owner":{"type":"string","minLength":1},"offset":{"$ref":"#/$defs/uint32"},
          "address":{"$ref":"#/$defs/uint32"},"size":{"$ref":"#/$defs/uint32"},
          "executable":{"type":"boolean"},"image":{"enum":["both","original","candidate"]}}},
        "memory":{"type":"object","required":["address"],"oneOf":[{"required":["hex"]},
          {"required":["size"]}],"properties":{"address":{"$ref":"#/$defs/uint32"},
          "hex":{"type":"string","minLength":2,"maxLength":2097152,"pattern":"^([0-9a-fA-F]{2})+$"},
          "size":{"$ref":"#/$defs/uint32"},"writable":{"type":"boolean"}}},
        "values":{"type":"object","additionalProperties":{"$ref":"#/$defs/uint32"}},
        "observation":{"type":"object","required":["name"],"oneOf":[{"required":["register"]},
          {"required":["address","type"]}],"properties":{"name":{"type":"string","minLength":1},
          "register":{"type":"string"},"address":{"$ref":"#/$defs/uint32"},
          "type":{"enum":["u8","u16","u32"]}}},
        "case":{"type":"object","required":["name"],"properties":{
          "name":{"type":"string","minLength":1},"registers":{"$ref":"#/$defs/values"},
          "stackArguments":{"type":"array","maxItems":32,"items":{"$ref":"#/$defs/uint32"}},
          "memory":{"type":"array","maxItems":256,"items":{"$ref":"#/$defs/memory"}},
          "observe":{"type":"array","maxItems":256,"items":{"$ref":"#/$defs/observation"}},
          "expectOriginal":{"$ref":"#/$defs/values"},"expectCandidate":{"$ref":"#/$defs/values"},
          "allowDifferences":{"type":"array","items":{"type":"string"}},
          "allowMemoryDifferences":{"type":"array","items":{"$ref":"#/$defs/range"}}}},
        "stub":{"type":"object","required":["address"],"properties":{
          "address":{"$ref":"#/$defs/uint32"},"name":{"type":"string"},
          "registers":{"$ref":"#/$defs/values"},"writes":{"type":"array","maxItems":128,
            "items":{"$ref":"#/$defs/memory"}}}}
      },
      "properties":{"op":{"const":"routine.check"},"candidateRom":{"type":"string","minLength":1},
        "useProjectBuild":{"type":"boolean"},
        "entry":{"$ref":"#/$defs/mapping"},"mappings":{"type":"array","maxItems":128,
          "items":{"$ref":"#/$defs/mapping"}},"budget":{"type":"integer","minimum":1,"maximum":1000000},
        "cases":{"type":"array","minItems":1,"maxItems":64,"items":{"$ref":"#/$defs/case"}},
        "stubs":{"type":"array","maxItems":128,"items":{"$ref":"#/$defs/stub"}}}
    })json")
                             .object();
    const auto response = QJsonDocument::fromJson(R"json({
      "type":"object","required":["operation","passed","conclusive","cases","scope"],
      "$defs":{"run":{"type":"object","required":["completed","guestInstructionAttempts",
        "lastAttemptedPc","observations","stubCalls"],"properties":{
        "completed":{"type":"boolean"},"guestInstructionAttempts":{"type":"integer","minimum":0},
        "lastAttemptedPc":{"type":"string"},"error":{"type":"string"},
        "lastInstruction":{"type":"string"},"observations":{"type":"object"},
        "clobberedPreservedRegisters":{"type":"array","items":{"type":"string"}},
        "stubCalls":{"type":"array","items":{"type":"object"}}}}},
      "properties":{"operation":{"const":"routine.check"},"passed":{"type":"boolean"},
        "conclusive":{"type":"boolean"},"originalRom":{"type":"string"},
        "candidateRom":{"type":"string"},"originalNormalizedSha256":{"type":"string"},
        "candidateNormalizedSha256":{"type":"string"},"entryAddress":{"type":"string"},
        "budgetPerCall":{"type":"integer"},"scope":{"type":"string"},
        "cases":{"type":"array","items":{"type":"object","required":["name","passed",
          "original","candidate","differences","failures"],"properties":{
          "name":{"type":"string"},"passed":{"type":"boolean"},
          "original":{"$ref":"#/$defs/run"},"candidate":{"$ref":"#/$defs/run"},
          "differences":{"type":"array"},"failures":{"type":"array","items":{"type":"string"}}}}}}
    })json")
                              .object();
    const auto sample = QJsonDocument::fromJson(R"json({
      "op":"routine.check", "candidateRom":"C:/work/exported.z64",
      "entry":{"offset":"0x1000","address":"0x80010000","size":16},
      "budget":100000,
      "cases":[{"name":"counter boundary", "registers":{"a0":"0x80020000"},
        "memory":[{"address":"0x80020000","hex":"00000019","writable":true}],
        "observe":[{"name":"counter","address":"0x80020000","type":"u32"}],
        "expectOriginal":{"counter":26},"expectCandidate":{"counter":26}}]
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
             {"entry", "{owner: exact single-part accepted function} OR {offset,address,size}; "
                       "offsets are normalized z64 ROM, addresses are explicit runtime RDRAM. "
                       "Implicit owner mappings require supported US revision 0 for every image "
                       "to which they apply; other layouts require verified explicit mappings."},
             {"mappings",
              "Optional array of owner or offset/address/size objects. executable defaults "
              "false; owner parts use catalog code flags. image=both|original|candidate. "
              "Map real dependencies and relocation payloads, never infer overlay deltas."},
             {"cases",
              "1..64 named objects; registers: o32 uint32 inputs; stackArguments: up to 32 "
              "uint32 inputs for fifth and following arguments at initial sp+16; memory: array of "
              "{address,hex OR size,writable:false}. size explicitly initializes zeros. "
              "observe: {name,register} OR {name,address,type:u8|u16|u32}. v0 built in; "
              "observe v1 explicitly if relevant. "
              "expectOriginal/expectCandidate: named uint32 expected outputs. "
              "allowDifferences:[names] requires both expectations. "
              "allowMemoryDifferences:[{address,size}] also requires covering allowed "
              "typed observations with both expectations for every differing byte."},
             {"stubs",
              "Optional [{address,name,registers:{v0:...,v1:...},writes:[memory objects]}]. "
              "Explicit fixed host replacements; call addresses/arguments must agree."},
             {"limits",
              "8 MiB RDRAM; fixed 64 KiB stack; 100000 instructions default, maximum "
              "1000000 per call; unsupported instructions/context fail incomplete. "
              "Nonstack memory differences capped at 128 reported bytes but all checked."},
             {"comparison",
              "All declared writable memory plus named observations and stub call traces "
              "are compared. Stack bytes excluded unless observed. A passed fixture is "
              "not complete gameplay proof; test boundary cases and all actual callers."}}}};
}
} // namespace lordly
