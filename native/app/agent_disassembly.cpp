#include "app/agent_disassembly.h"
#include "app/agent_symbol_index.h"
#include "engine/rom.h"
#include <QSet>
#include <QStringList>

namespace lordly {
namespace {
QString hex32(quint32 n) {
    return QString("0x%1").arg(n, 8, 16, QChar('0'));
}

bool isRdramAddress(quint32 addr) {
    return (addr >= 0x80000000u && addr < 0x80800000u) ||
           (addr >= 0xa0000000u && addr < 0xa0800000u);
}

quint32 normalizeKseg0(quint32 addr) {
    return (addr >= 0xa0000000u && addr < 0xa0800000u) ? (addr - 0x20000000u) : addr;
}

bool isBranchWord(quint32 pc, quint32 word, quint32 &destOut) {
    const int op = int(word >> 26);
    const int rs = int((word >> 21) & 31);
    const int rt = int((word >> 16) & 31);
    const int imm = qint16(word);
    const quint32 rel = pc + quint32(4 + imm * 4);
    if (op == 1 && (rt <= 3 || (rt >= 16 && rt <= 19))) {
        destOut = rel;
        return true;
    }
    if ((op >= 4 && op <= 7) || (op >= 20 && op <= 23)) {
        destOut = rel;
        return true;
    }
    if ((op == 16 || op == 17) && rs == 8 && rt <= 3) {
        destOut = rel;
        return true;
    }
    if (op == 2) {
        destOut = ((pc + 4) & 0xf0000000u) | ((word & 0x03ffffffu) << 2);
        return true;
    }
    return false;
}
} // namespace

QJsonObject DisassembledInstruction::json(bool hexWord) const {
    QJsonObject row{{"offset", offset},
                    {"address", qint64(address)},
                    {"word", hexWord ? QJsonValue(hex32(word)) : QJsonValue(qint64(word))},
                    {"instruction", instruction}};
    if (!comment.isEmpty())
        row["comment"] = comment;
    if (!access.isEmpty())
        row["access"] = access;
    if (hasTargetAddress)
        row["targetAddress"] = qint64(targetAddress);
    if (!targetSymbol.isEmpty())
        row["targetSymbol"] = targetSymbol;
    if (hasEffectiveAddress)
        row["effectiveAddress"] = qint64(effectiveAddress);
    if (!effectiveSymbol.isEmpty())
        row["effectiveSymbol"] = effectiveSymbol;
    return row;
}

QString disassembleGameWord(quint32 pc, quint32 word, bool knownAddress) {
    static const QStringList regs =
        QStringLiteral("zero at v0 v1 a0 a1 a2 a3 t0 t1 t2 t3 t4 t5 t6 t7 s0 s1 s2 s3 s4 s5 s6 s7 "
                       "t8 t9 k0 k1 gp sp fp ra")
            .split(' ');
    const int op = word >> 26, rs = (word >> 21) & 31, rt = (word >> 16) & 31;
    const int rd = (word >> 11) & 31, sa = (word >> 6) & 31, fn = word & 63;
    const int imm = qint16(word);
    const auto reg = [&](int i) { return "$" + regs[i]; };
    const auto fp = [](int i) { return "$f" + QString::number(i); };
    const int displacement = 4 + imm * 4;
    const auto target = knownAddress ? hex32(pc + quint32(displacement))
                                     : QString(displacement < 0 ? ".%1" : ".+%1").arg(displacement);
    const QString raw = ".word " + hex32(word);
    const auto ins = [](const QString &name, QStringList args) {
        return name + " " + args.join(", ");
    };
    const auto table = [](const char *ops, int index) {
        return QString::fromLatin1(ops).section(' ', index, index);
    };
    if (!word)
        return "nop";
    if (!op) {
        const auto name =
            table("sll - srl sra sllv - srlv srav jr jalr - - syscall break - sync mfhi mthi mflo "
                  "mtlo dsllv - dsrlv dsrav mult multu div divu dmult dmultu ddiv ddivu add addu "
                  "sub subu and or xor nor - - slt sltu dadd daddu dsub dsubu tge tgeu tlt tltu "
                  "teq - tne - dsll - dsrl dsra dsll32 - dsrl32 dsra32",
                  fn);
        if (name == "-")
            return raw;
        if (fn <= 3 || fn >= 56)
            return ins(name, {reg(rd), reg(rt), QString::number(sa)});
        if (fn <= 7 || (fn >= 20 && fn <= 23))
            return ins(name, {reg(rd), reg(rt), reg(rs)});
        if (fn == 8 || fn == 17 || fn == 19)
            return ins(name, {reg(rs)});
        if (fn == 9)
            return ins(name, {reg(rd), reg(rs)});
        if (fn == 12 || fn == 13)
            return ins(name, {QString::number((word >> 6) & 0xfffff)});
        if (fn == 15)
            return ins(name, {QString::number(sa)});
        if (fn == 16 || fn == 18)
            return ins(name, {reg(rd)});
        if (fn < 32)
            return ins(name, {reg(rs), reg(rt)});
        if (fn >= 48)
            return ins(name, {reg(rs), reg(rt), QString::number((word >> 6) & 1023)});
        return ins(name, {reg(rd), reg(rs), reg(rt)});
    }
    if (op == 1) {
        const auto name = table("bltz bgez bltzl bgezl - - - - tgei tgeiu tlti tltiu teqi - tnei - "
                                "bltzal bgezal bltzall bgezall",
                                rt);
        if (rt > 19 || name == "-")
            return raw;
        return ins(name, {reg(rs), rt >= 8 && rt <= 14 ? QString::number(imm) : target});
    }
    if (op == 2 || op == 3) {
        const auto destination = (word & 0x3ffffffu) << 2;
        return ins(op == 2 ? "j" : "jal",
                   {knownAddress ? hex32(((pc + 4) & 0xf0000000u) | destination)
                                 : "((PC+4) & 0xf0000000) | " + hex32(destination)});
    }
    if ((op >= 4 && op <= 7) || (op >= 20 && op <= 23)) {
        const auto name =
            table("beq bne blez bgtz beql bnel blezl bgtzl", op >= 20 ? op - 16 : op - 4);
        return (op & 2) ? ins(name, {reg(rs), target}) : ins(name, {reg(rs), reg(rt), target});
    }
    if (op >= 8 && op <= 15) {
        const auto name = table("addi addiu slti sltiu andi ori xori lui", op - 8);
        const auto value =
            op >= 12 ? QString("0x%1").arg(word & 65535, 0, 16) : QString::number(imm);
        return op == 15 ? ins(name, {reg(rt), value}) : ins(name, {reg(rt), reg(rs), value});
    }
    if (op == 24 || op == 25)
        return ins(op == 24 ? "daddi" : "daddiu", {reg(rt), reg(rs), QString::number(imm)});
    if (op == 16 || op == 17) {
        if (rs == 0 || rs == 1 || rs == 2 || rs == 4 || rs == 5 || rs == 6) {
            const auto move = table("mfc dmfc cfc - mtc dmtc ctc", rs) + QString::number(op - 16);
            const auto dst = op == 17 && rs != 2 && rs != 6 ? fp(rd) : "$" + QString::number(rd);
            return ins(move, {reg(rt), dst});
        }
        if (rs == 8 && rt <= 3)
            return ins(QString("bc%1").arg(op - 16) + table("f t fl tl", rt), {target});
        if (op == 16 && rs == 16) {
            if (fn == 24)
                return "eret";
            if (fn == 1)
                return "tlbr";
            if (fn == 2)
                return "tlbwi";
            if (fn == 6)
                return "tlbwr";
            if (fn == 8)
                return "tlbp";
        }
        if (op == 17 && (rs == 16 || rs == 17 || rs == 20 || rs == 21)) {
            const QString suffix = rs == 16 ? ".s" : rs == 17 ? ".d" : rs == 20 ? ".w" : ".l";
            if (fn < 16) {
                const auto name = table("add sub mul div sqrt abs mov neg round.l trunc.l ceil.l "
                                        "floor.l round.w trunc.w ceil.w floor.w",
                                        fn) +
                                  suffix;
                return fn < 4 ? ins(name, {fp(sa), fp(rd), fp(rt)}) : ins(name, {fp(sa), fp(rd)});
            }
            if (fn == 32 || fn == 33 || fn == 36 || fn == 37)
                return ins(QString("cvt.") + table("s d - - w l", fn - 32) + suffix,
                           {fp(sa), fp(rd)});
            if (fn >= 48)
                return ins("c." +
                               table("f un eq ueq olt ult ole ule sf ngle seq ngl lt nge le ngt",
                                     fn - 48) +
                               suffix,
                           {fp(rd), fp(rt)});
        }
        return raw;
    }
    if (op == 26 || op == 27 || op >= 32) {
        const auto name =
            op == 26   ? QString("ldl")
            : op == 27 ? QString("ldr")
                       : table("lb lh lwl lw lbu lhu lwr lwu sb sh swl sw sdl sdr swr cache ll "
                               "lwc1 lwc2 - lld ldc1 ldc2 ld sc swc1 swc2 - scd sdc1 sdc2 sd",
                               op - 32);
        if (name == "-")
            return raw;
        const auto dest = (op == 49 || op == 53 || op == 57 || op == 61) ? fp(rt)
                          : (op == 47 || op == 50 || op == 54 || op == 58 || op == 62)
                              ? QString::number(rt)
                              : reg(rt);
        return ins(name, {dest, QString("%1(%2)").arg(imm).arg(reg(rs))});
    }
    return raw;
}

QVector<DisassembledInstruction> disassembleGameBlock(const QByteArray &bytes, qsizetype startOffset,
                                                      qsizetype size, quint32 baseAddress,
                                                      bool knownAddress,
                                                      const AgentSymbolIndex *symbols,
                                                      const QString &contextPlacement) {
    QVector<DisassembledInstruction> out;
    if (startOffset < 0 || size <= 0 || startOffset > bytes.size() - size)
        return out;
    const qsizetype words = size / 4;
    out.reserve(words);

    QSet<quint32> branchTargets;
    if (knownAddress) {
        const quint32 endAddress = baseAddress + quint32(words * 4);
        for (qsizetype k = 0; k < words; ++k) {
            const quint32 pc = baseAddress + quint32(k * 4);
            const quint32 word = u32(bytes, startOffset + k * 4);
            quint32 dest = 0;
            if (isBranchWord(pc, word, dest) && dest >= baseAddress && dest < endAddress)
                branchTargets.insert(dest);
        }
    }

    struct HiReg {
        bool valid = false;
        quint16 hi = 0;
    };
    HiReg hiRegs[32]{};
    auto clearAllHi = [&] {
        for (auto &r : hiRegs)
            r = {};
    };
    auto clearCallerSavedHi = [&] {
        // Preserve $s0-$s7 (16..23), $gp (28), $sp (29), $fp (30) across calls.
        for (int r : {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 24, 25, 31})
            hiRegs[r] = {};
    };

    bool afterDelayClearAll = false;
    bool afterDelayClearCall = false;

    for (qsizetype k = 0; k < words; ++k) {
        const qint64 rel = k * 4;
        const quint32 pc = baseAddress + quint32(rel);
        const quint32 word = u32(bytes, startOffset + rel);
        if (knownAddress && k > 0 && branchTargets.contains(pc))
            clearAllHi();

        const bool runClearAll = afterDelayClearAll;
        const bool runClearCall = afterDelayClearCall;
        afterDelayClearAll = false;
        afterDelayClearCall = false;

        DisassembledInstruction row;
        row.offset = startOffset + rel;
        row.address = pc;
        row.word = word;
        row.instruction = disassembleGameWord(pc, word, knownAddress);

        const int op = int(word >> 26);
        const int rs = int((word >> 21) & 31);
        const int rt = int((word >> 16) & 31);
        const int rd = int((word >> 11) & 31);
        const int fn = int(word & 63);
        const qint16 simm = qint16(word);
        const quint16 uimm = quint16(word & 0xffffu);

        auto recordEffective = [&](quint32 addr, const QString &kind) {
            if (!isRdramAddress(addr))
                return;
            row.hasEffectiveAddress = true;
            row.effectiveAddress = addr;
            row.access = kind;
            QString annotation = hex32(addr);
            if (symbols) {
                const QString resolved = symbols->resolveRamSymbol(
                    normalizeKseg0(addr), contextPlacement, false, &row.effectiveSymbol);
                if (!resolved.isEmpty())
                    annotation += " " + resolved;
            }
            row.comment = annotation;
        };

        if (op == 15) { // lui $rt, uimm
            if (rt != 0)
                hiRegs[rt] = {true, uimm};
        } else if (op == 9) { // addiu $rt, $rs, simm
            if (rs != 0 && hiRegs[rs].valid)
                recordEffective((quint32(hiRegs[rs].hi) << 16) + quint32(qint32(simm)), "address");
            if (rt != 0)
                hiRegs[rt] = {};
        } else if (op == 13) { // ori $rt, $rs, uimm
            if (rs != 0 && hiRegs[rs].valid)
                recordEffective((quint32(hiRegs[rs].hi) << 16) | quint32(uimm), "address");
            if (rt != 0)
                hiRegs[rt] = {};
        } else if (op == 2 || op == 3) { // j / jal
            if (knownAddress) {
                row.hasTargetAddress = true;
                row.targetAddress = ((pc + 4) & 0xf0000000u) | ((word & 0x03ffffffu) << 2);
                row.access = op == 3 ? "call" : "jump";
                if (symbols) {
                    const QString resolved = symbols->resolveRamSymbol(
                        row.targetAddress, contextPlacement, true, &row.targetSymbol);
                    if (!resolved.isEmpty())
                        row.comment = resolved;
                }
            }
            if (op == 2)
                afterDelayClearAll = true;
            else
                afterDelayClearCall = true;
        } else if (op == 0 && (fn == 8 || fn == 9)) { // jr / jalr
            if (fn == 8) {
                afterDelayClearAll = true;
            } else {
                if (rd != 0)
                    hiRegs[rd] = {};
                afterDelayClearCall = true;
            }
        } else if (op == 26 || op == 27 || op >= 32) { // loads & stores
            const bool isStore = (op >= 40 && op <= 46) || op == 56 || op == 57 || op == 58 ||
                                 op == 60 || op == 61 || op == 62 || op == 63;
            const bool isCacheOrInvalid =
                op == 47 || op == 51 || op == 59; // cache or reserved opcodes
            if (!isCacheOrInvalid && rs != 0 && hiRegs[rs].valid) {
                recordEffective((quint32(hiRegs[rs].hi) << 16) + quint32(qint32(simm)),
                                isStore ? "write" : "read");
            }
            const bool writesGpr = !isStore && !isCacheOrInvalid && op != 49 && op != 50 &&
                                   op != 53 && op != 54;
            // SC and SCD replace the stored value with the success flag.
            if ((writesGpr || op == 56 || op == 60) && rt != 0)
                hiRegs[rt] = {};
        } else {
            quint32 branchDest = 0;
            if (knownAddress && isBranchWord(pc, word, branchDest)) {
                row.hasTargetAddress = true;
                row.targetAddress = branchDest;
                row.access = "branch";
                if (op == 1 && rt >= 16 && rt <= 19)
                    afterDelayClearCall = true; // bltzal / bgezal
            }
            if (op == 0) {
                if (rd != 0 && fn != 8 && fn != 12 && fn != 13 && fn != 15 &&
                    !(fn >= 24 && fn <= 31) && !(fn >= 48 && fn <= 54))
                    hiRegs[rd] = {};
            } else if ((op >= 8 && op <= 14) || op == 24 || op == 25) {
                if (rt != 0)
                    hiRegs[rt] = {};
            } else if ((op == 16 || op == 17) && (rs == 0 || rs == 1 || rs == 2)) {
                if (rt != 0)
                    hiRegs[rt] = {};
            }
        }

        if (runClearAll)
            clearAllHi();
        else if (runClearCall)
            clearCallerSavedHi();

        out.append(std::move(row));
    }
    return out;
}

} // namespace lordly
