#include "app/agent_common.h"
#include "app/agent_routine_internal.h"
#include "engine/effect_machine.h"
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>

namespace lordly::agent_routine {
constexpr quint32 stackAddress = 0x807e0000, stackSize = 0x10000;
const QStringList registerNames = {"zero", "at", "v0", "v1", "a0", "a1", "a2", "a3",
                                   "t0",   "t1", "t2", "t3", "t4", "t5", "t6", "t7",
                                   "s0",   "s1", "s2", "s3", "s4", "s5", "s6", "s7",
                                   "t8",   "t9", "k0", "k1", "gp", "sp", "fp", "ra"};

int reg(const QString &name) {
    const int r = registerNames.indexOf(name);
    if (r < 0)
        throw Error("Unknown integer register: " + name + "; use o32 names (v0, a0, sp, ...)");
    return r;
}
int floatReg(const QString &name) {
    static const QRegularExpression fprRe(QStringLiteral("^\\$?f([0-9]|[12][0-9]|3[01])$"),
                                          QRegularExpression::CaseInsensitiveOption);
    const auto m = fprRe.match(name.trimmed());
    if (!m.hasMatch())
        return -1;
    return m.captured(1).toInt();
}

namespace {
void setFloatRegisterValue(EffectMachine &machine, int fpr, const QJsonValue &val,
                           const QString &label) {
    if (val.isString()) {
        const QString s = val.toString().trimmed();
        if (s.startsWith("0x", Qt::CaseInsensitive)) {
            bool ok = false;
            const qulonglong raw = s.toULongLong(&ok, 16);
            if (!ok)
                throw Error("Invalid hex float register bits in " + label);
            if (s.size() > 10) {
                if ((fpr & 1) || fpr > 30)
                    throw Error("64-bit double hex requires an even FPR pair (f0, f2, ...): " +
                                label);
                machine.floating[fpr] = quint32(raw);
                machine.floating[fpr + 1] = quint32(raw >> 32);
            } else {
                machine.floating[fpr] = quint32(raw);
            }
            return;
        }
        bool ok = false;
        const double d = s.toDouble(&ok);
        if (!ok || !std::isfinite(d))
            throw Error("Invalid float register number in " + label);
        machine.single(fpr, float(d));
        return;
    }
    if (!val.isDouble() || !std::isfinite(val.toDouble()))
        throw Error(label + " must be a finite number or 0x... raw IEEE-754 hex string");
    machine.single(fpr, float(val.toDouble()));
}
} // namespace

Run run(const Rom &rom, const ImageMappings &mappings, const QJsonObject &c,
        const QVector<Observation> &obs, const QJsonArray &stubs, const QJsonArray &watchpointsSpec,
        quint32 entry, quint32 stopAddress, quint32 budget, bool strictIntegerOnly) {
    EffectMachine machine;
    Run result;
    QJsonArray actualCalls;
    quint32 instructionAttempts = 0;
    QVector<Region> regions;
    try {
        for (auto r : mappings.regions) {
            if (!r.directBytes) {
                if (quint64(r.offset) + r.size > quint64(rom.bytes().size()))
                    throw Error("ROM mapping extends beyond this image at " + hex(r.offset));
                r.bytes = rom.bytes().mid(r.offset, r.size);
            }
            append(regions, r);
        }
        for (const auto &v : array(c, "memory")) {
            const auto o = object(v, "memory region");
            Region r;
            r.address = mappings.address(agentUInt32(o.value("address"), "memory.address"));
            r.bytes = bytes(o);
            r.size = quint32(r.bytes.size());
            r.writable = o.value("writable").toBool(false);
            r.directBytes = true;
            overlayMemoryRegion(regions, std::move(r));
        }
        Region stack;
        stack.address = stackAddress;
        stack.size = stackSize;
        stack.bytes = QByteArray(stackSize, 0);
        stack.writable = stack.stack = stack.directBytes = true;
        const auto stackArguments = array(c, "stackArguments");
        if (stackArguments.size() > 32)
            throw Error("At most 32 integer stack arguments are supported");
        for (qsizetype i = 0; i < stackArguments.size(); ++i)
            put32(stack.bytes, stackSize - 0x100 + 16 + 4 * i,
                  agentUInt32(stackArguments[i], "stackArguments"));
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
            machine.registers[r] = agentUInt32(it.value(), "registers." + it.key());
        }
        if (c.contains("floatRegisters")) {
            const auto fprs = object(c.value("floatRegisters"), "floatRegisters");
            for (auto it = fprs.begin(); it != fprs.end(); ++it) {
                const int fpr = floatReg(it.key());
                if (fpr < 0)
                    throw Error("Unknown float register: " + it.key() + " (use f0..f31)");
                setFloatRegisterValue(machine, fpr, it.value(), "floatRegisters." + it.key());
            }
        }
        const auto before = machine.registers;
        const auto beforeFloat = machine.floating;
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
                                 (op == 0 && (fn == 8 || fn == 9)) || (op == 17 && rs == 8);
            if (pc == delaySlot && control)
                throw Error("Unsupported branch in a delay slot");
            delaySlot = control ? pc + 4 : 0;
            if (strictIntegerOnly && (op == 17 || op == 49 || op == 53 || op == 57 || op == 61))
                throw Error("FPU instructions require console validation; unsupported in strict "
                            "integer-only routine checks");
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

        QSet<quint32> watchAddresses;
        for (const auto &wv : watchpointsSpec) {
            const auto w = object(wv, "watchpoint");
            const auto wpAddr = mappings.address(agentUInt32(w.value("address"), "watchpoint.address"));
            physical(wpAddr, 4);
            if ((wpAddr & 3U) || watchAddresses.contains(wpAddr))
                throw Error("Watchpoint addresses must be word-aligned and unique");
            watchAddresses.insert(wpAddr);
            const QString wpName = w.value("name").toString(hex(wpAddr));
            const QJsonArray wpRegs = array(w, "registers");
            machine.observe(wpAddr, [&, wpAddr, wpName, wpRegs]() {
                if (result.watchpoints.size() >= 1024)
                    return;
                QJsonObject snap;
                for (const auto &rv : wpRegs) {
                    const QString rName = rv.toString();
                    const int fpr = floatReg(rName);
                    if (fpr >= 0)
                        snap.insert(rName, double(machine.single(fpr)));
                    else
                        snap.insert(rName, double(machine.registers[reg(rName)]));
                }
                result.watchpoints.append(
                    QJsonObject{{"name", wpName}, {"address", hex(wpAddr)}, {"registers", snap}});
            });
        }

        QSet<quint32> serviceAddresses;
        QJsonArray stubbedMounted;
        for (const auto &v : stubs) {
            const auto s = object(v, "stub");
            const auto logical = agentUInt32(s.value("address"), "stub.address");
            const auto address = mappings.address(logical);
            physical(address, 4);
            if (address % 4 || serviceAddresses.contains(address))
                throw Error("Stub addresses must be aligned and unique");
            serviceAddresses.insert(address);
            for (const auto &r : regions) {
                if (overlaps(r, Region{address, 4})) {
                    if (r.writable)
                        throw Error("Stub overlaps writable memory at " + hex(address));
                    stubbedMounted.append(hex(address));
                    break;
                }
            }
            const auto returns = s.contains("registers")
                                     ? object(s.value("registers"), "stub.registers")
                                     : QJsonObject{};
            const auto floatReturns = s.contains("floatRegisters")
                                          ? object(s.value("floatRegisters"), "stub.floatRegisters")
                                          : QJsonObject{};
            const auto writes = array(s, "writes");
            if (writes.size() > 128)
                throw Error("At most 128 writes are supported per stub");
            qsizetype stubBytes = 0;
            for (const auto &w : writes)
                stubBytes += bytes(object(w, "stub write")).size();
            if (stubBytes > 4096)
                throw Error("At most 4096 fixed bytes may be written per stub invocation");
            machine.service(address, [&, s, address, logical, returns, floatReturns, writes]() {
                if (result.calls.size() >= 4096)
                    throw Error("Stub-call trace limit (4096) exceeded");
                QJsonArray args;
                for (int r = 4; r <= 7; ++r)
                    args.append(double(machine.registers[r]));
                // Compare calls by the fixture address, but expose the executed PC in each trace.
                QJsonObject call{{"name", s.value("name").toString(hex(logical))},
                                 {"address", hex(logical)}, {"arguments", args}};
                result.calls.append(call);
                call["address"] = hex(address);
                actualCalls.append(call);
                for (auto it = returns.begin(); it != returns.end(); ++it) {
                    const int r = reg(it.key());
                    if (r != 2 && r != 3)
                        throw Error("Stubs may supply integer v0/v1 only");
                    machine.registers[r] = agentUInt32(it.value(), "stub.registers." + it.key());
                }
                for (auto it = floatReturns.begin(); it != floatReturns.end(); ++it) {
                    const int fpr = floatReg(it.key());
                    if (fpr != 0 && fpr != 1)
                        throw Error("Stubs may supply float f0/f1 only");
                    setFloatRegisterValue(machine, fpr, it.value(),
                                          "stub.floatRegisters." + it.key());
                }
                for (const auto &w : writes) {
                    const auto o = object(w, "stub write");
                    const auto a = mappings.address(agentUInt32(o.value("address"), "stub.write.address"));
                    const auto data = bytes(o);
                    for (qsizetype i = 0; i < data.size(); ++i)
                        machine.byte(a + quint32(i), quint8(data[i]));
                }
            });
        }
        if (!stubbedMounted.isEmpty())
            result.report.insert("stubbedMountedAddresses", stubbedMounted);

        const bool stoppedEarly = stopAddress ? machine.callUntil(entry, stopAddress, budget)
                                              : (machine.call(entry, budget), false);
        if (stopAddress)
            result.report.insert("stoppedAtAddress", stoppedEarly);

        QJsonArray abiErrors;
        if (!stoppedEarly) {
            for (int r = 16; r <= 23; ++r)
                if (machine.registers[r] != before[r])
                    abiErrors.append(registerNames[r]);
            for (int r : {28, 29, 30})
                if (machine.registers[r] != before[r])
                    abiErrors.append(registerNames[r]);
            for (int f = 20; f <= 31; ++f)
                if (machine.floating[f] != beforeFloat[f])
                    abiErrors.append(QString("f%1").arg(f));
        }
        result.report.insert("clobberedPreservedRegisters", abiErrors);
        if (!abiErrors.isEmpty())
            throw Error("Routine did not preserve its o32 callee-saved registers");
        for (auto o : obs) {
            if (o.address) o.address = mappings.address(o.address);
            switch (o.kind) {
            case ObsKind::IntReg:
                result.values.insert(o.name, double(machine.registers[o.index]));
                break;
            case ObsKind::FloatReg32:
                result.values.insert(o.name, o.size == 4 ? double(machine.floating[o.index])
                                                         : double(machine.single(o.index)));
                break;
            case ObsKind::FloatReg64:
                result.values.insert(o.name, machine.real(o.index));
                break;
            case ObsKind::MemU8:
                result.values.insert(o.name, double(machine.byte(o.address)));
                break;
            case ObsKind::MemU16:
                result.values.insert(o.name, double(machine.half(o.address)));
                break;
            case ObsKind::MemU32:
                result.values.insert(o.name, double(machine.word(o.address)));
                break;
            case ObsKind::MemF32:
                result.values.insert(o.name, double(machine.number(o.address)));
                break;
            case ObsKind::MemF64: {
                const quint64 bits =
                    (quint64(machine.word(o.address)) << 32) | machine.word(o.address + 4);
                result.values.insert(o.name, std::bit_cast<double>(bits));
                break;
            }
            }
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
    result.report.insert("stubCalls", actualCalls);
    if (!result.watchpoints.isEmpty())
        result.report.insert("watchpointHits", result.watchpoints);
    return result;
}
} // namespace lordly::agent_routine
