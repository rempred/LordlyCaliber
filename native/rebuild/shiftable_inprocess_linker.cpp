#include "rebuild/shiftable_inprocess_linker.h"
#include <QHash>
#include <QRegularExpression>
#include <algorithm>
#include <cstring>

namespace lordly::shift {
namespace {

constexpr quint32 kShtNull = 0U;
constexpr quint32 kShtProgbits = 1U;
constexpr quint32 kShtSymtab = 2U;
constexpr quint32 kShtStrtab = 3U;
constexpr quint32 kShtRela = 4U;
constexpr quint32 kShtNobits = 8U;
constexpr quint32 kShtRel = 9U;
constexpr quint32 kShtMipsReginfo = 0x70000006U;

constexpr quint32 kShfWrite = 1U;
constexpr quint32 kShfAlloc = 2U;
constexpr quint32 kShfMipsGprel = 0x10000000U;

constexpr quint16 kShnUndef = 0U;
constexpr quint16 kShnAbs = 0xFFF1U;

constexpr quint32 kRMips32 = 2U;
constexpr quint32 kRMips26 = 4U;
constexpr quint32 kRMipsHi16 = 5U;
constexpr quint32 kRMipsLo16 = 6U;

inline void appendBe16(QByteArray &out, quint16 v) {
    out.append(char((v >> 8) & 0xFFU));
    out.append(char(v & 0xFFU));
}

inline void appendBe32(QByteArray &out, quint32 v) {
    out.append(char((v >> 24) & 0xFFU));
    out.append(char((v >> 16) & 0xFFU));
    out.append(char((v >> 8) & 0xFFU));
    out.append(char(v & 0xFFU));
}

inline bool isPowerOfTwo(quint32 n) { return n != 0U && (n & (n - 1U)) == 0U; }

struct ElfWriterSec {
    QByteArray name;
    quint32 type = 0, flags = 0, addr = 0, offset = 0, size = 0;
    quint32 link = 0, info = 0, align = 0, entsize = 0;
    QByteArray body;
};

QByteArray serializeRelocatableElf32Be(QVector<ElfWriterSec> sections) {
    // Section 0 is always SHT_NULL; append .shstrtab last.
    QByteArray shstrtab(1, '\0');
    QVector<quint32> nameOffsets;
    nameOffsets.reserve(sections.size() + 2);
    nameOffsets.append(0U); // NULL section
    for (const auto &s : sections) {
        nameOffsets.append(quint32(shstrtab.size()));
        shstrtab.append(s.name);
        shstrtab.append('\0');
    }
    const quint32 shstrNameOff = quint32(shstrtab.size());
    shstrtab.append(".shstrtab");
    shstrtab.append('\0');

    ElfWriterSec shstrSec;
    shstrSec.name = ".shstrtab";
    shstrSec.type = kShtStrtab;
    shstrSec.align = 1U;
    shstrSec.size = quint32(shstrtab.size());
    shstrSec.body = shstrtab;
    sections.append(std::move(shstrSec));
    nameOffsets.append(shstrNameOff);

    const quint16 shnum = quint16(sections.size() + 1);
    const quint16 shstrndx = quint16(shnum - 1);

    QByteArray out;
    out.reserve(512);
    // 52-byte ELF32 header (placeholder e_shoff patched below)
    out.append("\x7F""ELF\x01\x02\x01\x00", 8);
    out.append(QByteArray(8, '\0')); // EI_PAD
    appendBe16(out, 1U);             // ET_REL
    appendBe16(out, 8U);             // EM_MIPS
    appendBe32(out, 1U);             // EV_CURRENT
    appendBe32(out, 0U);             // e_entry
    appendBe32(out, 0U);             // e_phoff
    appendBe32(out, 0U);             // e_shoff (patched)
    appendBe32(out, 0x20001001U);    // e_flags (MIPS3, O32, non-PIC)
    appendBe16(out, 52U);            // e_ehsize
    appendBe16(out, 0U);             // e_phentsize
    appendBe16(out, 0U);             // e_phnum
    appendBe16(out, 40U);            // e_shentsize
    appendBe16(out, shnum);          // e_shnum
    appendBe16(out, shstrndx);       // e_shstrndx

    for (auto &s : sections) {
        if (s.type == kShtNobits) {
            s.offset = quint32(out.size());
            continue;
        }
        const quint32 padAlign = std::max<quint32>(1U, s.align);
        const quint32 alignedOff = aligned(quint64(out.size()), padAlign);
        if (alignedOff > quint32(out.size()))
            out.append(QByteArray(qsizetype(alignedOff - quint32(out.size())), '\0'));
        s.offset = quint32(out.size());
        s.size = quint32(s.body.size());
        out.append(s.body);
    }
    const quint32 shoff = aligned(quint64(out.size()), 4U);
    if (shoff > quint32(out.size()))
        out.append(QByteArray(qsizetype(shoff - quint32(out.size())), '\0'));
    put32(out, 32, shoff);

    // NULL section header
    out.append(QByteArray(40, '\0'));
    for (int i = 0; i < sections.size(); ++i) {
        const auto &s = sections.at(i);
        appendBe32(out, nameOffsets.at(i + 1));
        appendBe32(out, s.type);
        appendBe32(out, s.flags);
        appendBe32(out, s.addr);
        appendBe32(out, s.offset);
        appendBe32(out, s.size);
        appendBe32(out, s.link);
        appendBe32(out, s.info);
        appendBe32(out, s.align);
        appendBe32(out, s.entsize);
    }
    return out;
}

// --- Lightweight raw ELF32 BE parser for in-process linking ---

struct RawSec {
    QString name;
    quint32 index = 0;
    quint32 type = 0, flags = 0, offset = 0, size = 0, link = 0, info = 0, align = 0, entsize = 0;
};

struct RawSym {
    QString name;
    quint32 value = 0, size = 0;
    quint8 binding = 0, type = 0;
    quint16 shndx = 0;
};

struct RawRel {
    quint32 offset = 0, symIdx = 0, type = 0;
};

struct ParsedObj {
    const QByteArray *bytes = nullptr;
    QVector<RawSec> sections;
    QHash<QString, int> secByName;
    QVector<RawSym> symbols;
    QHash<int, QVector<RawRel>> relsByTargetSec;
};

bool parseRawObject(const QByteArray &b, ParsedObj &out) {
    out.bytes = &b;
    if (b.size() < 52 || b.first(7) != QByteArray::fromHex("7f454c46010201"))
        return false;
    if (u16(b, 16) != 1U || u16(b, 18) != 8U || u32(b, 20) != 1U ||
        u16(b, 40) != 52U || u16(b, 46) != 40U || (u32(b, 36) & 6U) != 0U)
        return false;
    const quint32 shoff = u32(b, 32);
    const quint16 shnum = u16(b, 48);
    const quint16 shstrndx = u16(b, 50);
    if (shoff < 52U || (shoff & 3U) != 0U || quint64(shoff) + quint64(shnum) * 40ULL > quint64(b.size()) ||
        shstrndx == 0U || shstrndx >= shnum)
        return false;
    const quint32 strHdr = shoff + quint32(shstrndx) * 40U;
    if (u32(b, strHdr + 4) != kShtStrtab)
        return false;
    const quint32 shstrOff = u32(b, strHdr + 16);
    const quint32 shstrSize = u32(b, strHdr + 20);
    if (quint64(shstrOff) + shstrSize > quint64(b.size()))
        return false;

    auto readStr = [&](quint32 tblOff, quint32 tblSize, quint32 nameOff, QString &res) -> bool {
        if (nameOff >= tblSize) return false;
        const char *base = b.constData() + tblOff;
        const void *nul = std::memchr(base + nameOff, '\0', size_t(tblSize - nameOff));
        if (!nul) return false;
        res = QString::fromLatin1(base + nameOff, qsizetype(static_cast<const char *>(nul) - (base + nameOff)));
        return true;
    };

    out.sections.resize(shnum);
    int symtabIdx = -1;
    for (int i = 0; i < shnum; ++i) {
        const quint32 h = shoff + quint32(i) * 40U;
        RawSec s;
        s.index = quint32(i);
        s.type = u32(b, h + 4);
        s.flags = u32(b, h + 8);
        s.offset = u32(b, h + 16);
        s.size = u32(b, h + 20);
        s.link = u32(b, h + 24);
        s.info = u32(b, h + 28);
        s.align = u32(b, h + 32);
        s.entsize = u32(b, h + 36);
        if (i > 0 && s.type != kShtNull) {
            if (!readStr(shstrOff, shstrSize, u32(b, h), s.name))
                return false;
            if (s.type == kShtRela || (s.flags & kShfMipsGprel) != 0U)
                return false;
            if (s.align != 0U && (!isPowerOfTwo(s.align) || s.align > 65536U))
                return false;
            if (s.type != kShtNobits && s.size > 0U && quint64(s.offset) + s.size > quint64(b.size()))
                return false;
            if ((s.name == ".sbss" || s.name == ".scommon") && s.size > 0U)
                return false;
            if (s.type == kShtSymtab)
                symtabIdx = i;
            out.secByName.insert(s.name, i);
        }
        out.sections[i] = std::move(s);
    }
    if (symtabIdx <= 0)
        return false;
    const auto &st = out.sections.at(symtabIdx);
    if (st.size < 16U || (st.size % 16U) != 0U || st.entsize != 16U ||
        st.link == 0U || st.link >= quint32(shnum))
        return false;
    const auto &strSec = out.sections.at(int(st.link));
    if (strSec.type != kShtStrtab)
        return false;

    const int symCount = int(st.size / 16U);
    out.symbols.resize(symCount);
    for (int i = 0; i < symCount; ++i) {
        const quint32 at = st.offset + quint32(i) * 16U;
        RawSym sym;
        const quint32 stName = u32(b, at);
        if (stName != 0U && !readStr(strSec.offset, strSec.size, stName, sym.name))
            return false;
        sym.value = u32(b, at + 4);
        sym.size = u32(b, at + 8);
        const quint8 info = u8(b, at + 12);
        const quint8 other = u8(b, at + 13);
        sym.binding = info >> 4;
        sym.type = info & 0x0FU;
        sym.shndx = u16(b, at + 14);
        if (sym.binding > 1U || other != 0U)
            return false;
        if (sym.shndx >= 0xFF00U && sym.shndx != kShnAbs)
            return false; // Reject SHN_COMMON (0xFFF2) & exotic sections -> fallback to ld.
        if (sym.shndx != kShnUndef && sym.shndx != kShnAbs && sym.shndx >= shnum)
            return false;
        out.symbols[i] = std::move(sym);
    }

    for (int i = 1; i < shnum; ++i) {
        const auto &s = out.sections.at(i);
        if (s.type != kShtRel) continue;
        if (s.size == 0U) continue;
        if ((s.size % 8U) != 0U || s.entsize != 8U || s.link != quint32(symtabIdx) ||
            s.info == 0U || s.info >= quint32(shnum))
            return false;
        const auto &target = out.sections.at(int(s.info));
        if (target.type != kShtProgbits || (target.flags & kShfAlloc) == 0U)
            return false;
        QVector<RawRel> rels;
        rels.reserve(int(s.size / 8U));
        for (quint32 off = 0; off < s.size; off += 8U) {
            const quint32 rOff = u32(b, s.offset + off);
            const quint32 rInfo = u32(b, s.offset + off + 4U);
            const quint32 rType = rInfo & 0xFFU;
            const quint32 rSym = rInfo >> 8;
            if (rSym == 0U || rSym >= quint32(symCount) || (rOff & 3U) != 0U ||
                quint64(rOff) + 4ULL > quint64(target.size))
                return false;
            if (rType != kRMips32 && rType != kRMips26 && rType != kRMipsHi16 && rType != kRMipsLo16)
                return false;
            rels.append({rOff, rSym, rType});
        }
        out.relsByTargetSec.insert(int(s.info), std::move(rels));
    }
    return true;
}

// --- Linker script parser for our exact emitted GNU ld subset ---

struct ScriptConstAssign {
    QString name;
    quint32 value = 0;
};

struct ScriptRelAssign {
    QString name;
    QString target;
    quint32 delta = 0;
};

struct InnerStmt {
    enum class Kind { PhasePad, DotAdvance, DotSymbol, ObjInput, WildInput };
    Kind kind = Kind::WildInput;
    quint32 num = 0;
    int objIdx = -1;
    QString text;
};

struct OutSecSpec {
    QString name;
    bool hasExplicitAddr = false;
    quint32 explicitAddr = 0;
    bool noload = false;
    quint32 alignBefore = 0;
    QVector<InnerStmt> stmts;
};

struct ParsedScript {
    QVector<ScriptConstAssign> constAssigns;
    QVector<ScriptRelAssign> relAssigns;
    QVector<OutSecSpec> sections;
};

bool parseUintLiteral(const QString &tok, quint32 &val) {
    bool ok = false;
    qulonglong v = 0;
    if (tok.startsWith(QLatin1String("0x"), Qt::CaseInsensitive))
        v = tok.mid(2).toULongLong(&ok, 16);
    else
        v = tok.toULongLong(&ok, 10);
    if (!ok || v > 0xFFFFFFFFULL) return false;
    val = quint32(v);
    return true;
}

bool parseTopLevelStatement(const QString &stmt, ParsedScript &out) {
    const QString s = stmt.trimmed();
    if (s.isEmpty() || s == QLatin1String("OUTPUT_ARCH(mips)"))
        return true;
    static const QRegularExpression constRe(
        QStringLiteral("^([A-Za-z_.$][A-Za-z0-9_.$]*)\\s*=\\s*(0[xX][0-9a-fA-F]+|[0-9]+)$"));
    if (const auto m = constRe.match(s); m.hasMatch()) {
        quint32 v = 0;
        if (!parseUintLiteral(m.captured(2), v)) return false;
        out.constAssigns.append({m.captured(1), v});
        return true;
    }
    static const QRegularExpression relRe(
        QStringLiteral("^([A-Za-z_.$][A-Za-z0-9_.$]*)\\s*=\\s*([A-Za-z_.$][A-Za-z0-9_.$]*)\\s*\\+\\s*(0[xX][0-9a-fA-F]+|[0-9]+)$"));
    if (const auto m = relRe.match(s); m.hasMatch()) {
        quint32 delta = 0;
        if (!parseUintLiteral(m.captured(3), delta)) return false;
        out.relAssigns.append({m.captured(1), m.captured(2), delta});
        return true;
    }
    return false;
}

bool parseSectionBody(const QString &body, QVector<InnerStmt> &stmts) {
    // Parse sequentially so we accept semicolon-terminated assignments and input specs
    // (which may appear space-separated on one line or across multiple lines).
    int i = 0;
    const int n = body.size();
    auto skipWs = [&]() {
        while (i < n && body.at(i).isSpace()) ++i;
    };
    static const QRegularExpression phaseRe(
        QStringLiteral("^\\.\\s*=\\s*\\.\\s*\\+\\s*\\(\\(\\s*([0-9]+)\\s*-\\s*\\(\\.\\s*&\\s*15\\)\\)\\s*&\\s*15\\)\\s*;"));
    static const QRegularExpression advRe(
        QStringLiteral("^\\.\\s*=\\s*\\.\\s*\\+\\s*(0[xX][0-9a-fA-F]+|[0-9]+)\\s*;"));
    static const QRegularExpression dotSymRe(
        QStringLiteral("^([A-Za-z_.$][A-Za-z0-9_.$]*)\\s*=\\s*\\.\\s*;"));
    static const QRegularExpression objInRe(
        QStringLiteral("^u([0-9]+)\\.o\\(\\s*([A-Za-z0-9_.$]+)\\s*\\)"));
    static const QRegularExpression wildInRe(
        QStringLiteral("^\\*\\(\\s*([A-Za-z0-9_.$]+)\\s*\\)"));

    while (true) {
        skipWs();
        if (i >= n) break;
        const QStringView rem(body.constData() + i, n - i);
        if (const auto m1 = phaseRe.matchView(rem); m1.hasMatch()) {
            quint32 p = 0;
            if (!parseUintLiteral(m1.captured(1), p)) return false;
            stmts.append({InnerStmt::Kind::PhasePad, p, -1, {}});
            i += int(m1.capturedLength());
        } else if (const auto m2 = advRe.matchView(rem); m2.hasMatch()) {
            quint32 d = 0;
            if (!parseUintLiteral(m2.captured(1), d)) return false;
            stmts.append({InnerStmt::Kind::DotAdvance, d, -1, {}});
            i += int(m2.capturedLength());
        } else if (const auto m3 = dotSymRe.matchView(rem); m3.hasMatch()) {
            stmts.append({InnerStmt::Kind::DotSymbol, 0U, -1, m3.captured(1)});
            i += int(m3.capturedLength());
        } else if (const auto m4 = objInRe.matchView(rem); m4.hasMatch()) {
            bool ok = false;
            const int idx = m4.captured(1).toInt(&ok);
            if (!ok || idx < 0) return false;
            stmts.append({InnerStmt::Kind::ObjInput, 0U, idx, m4.captured(2)});
            i += int(m4.capturedLength());
        } else if (const auto m5 = wildInRe.matchView(rem); m5.hasMatch()) {
            stmts.append({InnerStmt::Kind::WildInput, 0U, -1, m5.captured(1)});
            i += int(m5.capturedLength());
        } else {
            return false;
        }
    }
    return true;
}

bool parseLinkerScript(const QString &script, ParsedScript &out) {
    const int secKw = script.indexOf(QLatin1String("SECTIONS"));
    if (secKw < 0) return false;
    const int openBrace = script.indexOf(QLatin1Char('{'), secKw + 8);
    if (openBrace < 0) return false;
    // Find matching closing brace for SECTIONS { ... }
    int depth = 0;
    int closeBrace = -1;
    for (int i = openBrace; i < script.size(); ++i) {
        const QChar c = script.at(i);
        if (c == QLatin1Char('{')) ++depth;
        else if (c == QLatin1Char('}')) {
            if (--depth == 0) {
                closeBrace = i;
                break;
            }
        }
    }
    if (closeBrace < 0) return false;

    auto parseTopBlock = [&](const QString &block) -> bool {
        int pos = 0;
        while (pos < block.size()) {
            while (pos < block.size() && block.at(pos).isSpace()) ++pos;
            if (pos >= block.size()) break;
            if (block.mid(pos).startsWith(QLatin1String("OUTPUT_ARCH(mips)"))) {
                pos += 17;
                continue;
            }
            const int semi = block.indexOf(QLatin1Char(';'), pos);
            if (semi < 0) return false;
            if (!parseTopLevelStatement(block.mid(pos, semi - pos), out))
                return false;
            pos = semi + 1;
        }
        return true;
    };

    if (!parseTopBlock(script.left(secKw))) return false;
    if (!parseTopBlock(script.mid(closeBrace + 1))) return false;

    const QString inner = script.mid(openBrace + 1, closeBrace - openBrace - 1);
    int i = 0;
    const int n = inner.size();
    quint32 pendingAlign = 0;
    static const QRegularExpression alignRe(
        QStringLiteral("^\\.\\s*=\\s*ALIGN\\(\\s*([0-9]+)\\s*\\)\\s*;"));
    static const QRegularExpression secHdrRe(
        QStringLiteral("^([A-Za-z0-9_.$]+)(?:\\s+(0[xX][0-9a-fA-F]+|[0-9]+))?(?:\\s*\\(\\s*NOLOAD\\s*\\))?\\s*:\\s*\\{"));

    while (true) {
        while (i < n && inner.at(i).isSpace()) ++i;
        if (i >= n) break;
        const QStringView rem(inner.constData() + i, n - i);
        if (const auto m = alignRe.matchView(rem); m.hasMatch()) {
            quint32 a = 0;
            if (!parseUintLiteral(m.captured(1), a) || !isPowerOfTwo(a))
                return false;
            pendingAlign = std::max(pendingAlign, a);
            i += int(m.capturedLength());
            continue;
        }
        const auto m = secHdrRe.matchView(rem);
        if (!m.hasMatch())
            return false;
        OutSecSpec spec;
        spec.name = m.captured(1);
        spec.alignBefore = pendingAlign;
        pendingAlign = 0;
        if (!m.captured(2).isEmpty()) {
            spec.hasExplicitAddr = true;
            if (!parseUintLiteral(m.captured(2), spec.explicitAddr))
                return false;
        }
        spec.noload = m.captured(0).contains(QLatin1String("NOLOAD"));
        const int bodyStart = i + int(m.capturedLength());
        const int bodyEnd = inner.indexOf(QLatin1Char('}'), bodyStart);
        if (bodyEnd < 0) return false;
        if (!parseSectionBody(inner.mid(bodyStart, bodyEnd - bodyStart), spec.stmts))
            return false;
        out.sections.append(std::move(spec));
        i = bodyEnd + 1;
    }
    return !out.sections.isEmpty();
}

} // namespace

QByteArray synthesizeRetainedElf(const QByteArray &dataBytes, quint32 bssBytes,
                                 const QVector<RetainedElfSymbol> &symbols) {
    if (dataBytes.isEmpty() && bssBytes == 0U && symbols.isEmpty())
        return {};

    QVector<ElfWriterSec> secs;
    int dataSecIdx = 0;
    int bssSecIdx = 0;
    if (!dataBytes.isEmpty()) {
        ElfWriterSec s;
        s.name = ".data";
        s.type = kShtProgbits;
        s.flags = kShfWrite | kShfAlloc;
        s.align = 16U;
        s.body = dataBytes;
        const quint32 padded = aligned(quint64(s.body.size()), 16U);
        if (padded > quint32(s.body.size()))
            s.body.append(QByteArray(qsizetype(padded - quint32(s.body.size())), '\0'));
        s.size = quint32(s.body.size());
        dataSecIdx = int(secs.size()) + 1;
        secs.append(std::move(s));
    }
    if (bssBytes > 0U) {
        ElfWriterSec s;
        s.name = ".bss";
        s.type = kShtNobits;
        s.flags = kShfWrite | kShfAlloc;
        s.align = 16U;
        s.size = aligned(bssBytes, 16U);
        bssSecIdx = int(secs.size()) + 1;
        secs.append(std::move(s));
    }

    // Build .strtab + .symtab (locals first: NULL + section syms, then globals).
    QByteArray strtab(1, '\0');
    QByteArray symtab;
    auto pushSym = [&](quint32 nameOff, quint32 value, quint32 size, quint8 info, quint16 shndx) {
        appendBe32(symtab, nameOff);
        appendBe32(symtab, value);
        appendBe32(symtab, size);
        symtab.append(char(info));
        symtab.append('\0');
        appendBe16(symtab, shndx);
    };
    pushSym(0U, 0U, 0U, 0U, 0U); // STN_UNDEF
    quint32 localCount = 1U;
    if (dataSecIdx > 0) {
        pushSym(0U, 0U, 0U, 0x03U, quint16(dataSecIdx)); // STB_LOCAL, STT_SECTION
        ++localCount;
    }
    if (bssSecIdx > 0) {
        pushSym(0U, 0U, 0U, 0x03U, quint16(bssSecIdx)); // STB_LOCAL, STT_SECTION
        ++localCount;
    }
    for (const auto &sym : symbols) {
        const quint16 shndx = quint16(sym.isBss ? bssSecIdx : dataSecIdx);
        const quint32 nameOff = quint32(strtab.size());
        strtab.append(sym.name.toLatin1());
        strtab.append('\0');
        pushSym(nameOff, sym.offset, 0U, 0x11U, shndx); // STB_GLOBAL, STT_OBJECT
    }

    const quint32 strtabIdx = quint32(secs.size()) + 2U; // .symtab is +1, .strtab is +2
    ElfWriterSec symSec;
    symSec.name = ".symtab";
    symSec.type = kShtSymtab;
    symSec.align = 4U;
    symSec.entsize = 16U;
    symSec.link = strtabIdx;
    symSec.info = localCount;
    symSec.body = std::move(symtab);
    secs.append(std::move(symSec));

    ElfWriterSec strSec;
    strSec.name = ".strtab";
    strSec.type = kShtStrtab;
    strSec.align = 1U;
    strSec.body = std::move(strtab);
    secs.append(std::move(strSec));

    return serializeRelocatableElf32Be(std::move(secs));
}

QByteArray synthesizeBssSpacerElf(quint32 bytes) {
    QVector<ElfWriterSec> secs;
    ElfWriterSec bss;
    bss.name = ".bss";
    bss.type = kShtNobits;
    bss.flags = kShfWrite | kShfAlloc;
    bss.align = 1U;
    bss.size = bytes;
    secs.append(std::move(bss));

    QByteArray symtab;
    auto pushSym = [&](quint32 nameOff, quint32 value, quint32 size, quint8 info, quint16 shndx) {
        appendBe32(symtab, nameOff);
        appendBe32(symtab, value);
        appendBe32(symtab, size);
        symtab.append(char(info));
        symtab.append('\0');
        appendBe16(symtab, shndx);
    };
    pushSym(0U, 0U, 0U, 0U, 0U);
    pushSym(0U, 0U, 0U, 0x03U, 1U); // .bss section symbol

    ElfWriterSec symSec;
    symSec.name = ".symtab";
    symSec.type = kShtSymtab;
    symSec.align = 4U;
    symSec.entsize = 16U;
    symSec.link = 3U; // .strtab
    symSec.info = 2U;
    symSec.body = std::move(symtab);
    secs.append(std::move(symSec));

    ElfWriterSec strSec;
    strSec.name = ".strtab";
    strSec.type = kShtStrtab;
    strSec.align = 1U;
    strSec.body = QByteArray(1, '\0');
    secs.append(std::move(strSec));

    return serializeRelocatableElf32Be(std::move(secs));
}

std::optional<Elf> tryLinkObjectsInProcess(const QVector<QByteArray> &objects,
                                           const QString &script) {
    if (objects.isEmpty())
        return std::nullopt;
    ParsedScript parsedScript;
    if (!parseLinkerScript(script, parsedScript))
        return std::nullopt;

    QVector<ParsedObj> objs(objects.size());
    for (int oi = 0; oi < objects.size(); ++oi) {
        if (!parseRawObject(objects.at(oi), objs[oi]))
            return std::nullopt;
    }

    // Track placement of each input section (objIdx -> secIdx -> {placed, outSecName, vma}).
    struct PlacedPart {
        bool placed = false;
        int outSecIdx = -1;
        quint32 vma = 0;
    };
    QVector<QVector<PlacedPart>> partMap(objs.size());
    for (int oi = 0; oi < objs.size(); ++oi)
        partMap[oi].resize(objs.at(oi).sections.size());

    struct BuiltOutSec {
        QString name;
        quint32 address = 0;
        quint32 size = 0;
        quint32 align = 1U;
        quint32 type = kShtProgbits;
        quint32 flags = kShfAlloc;
        QByteArray payload;
        struct Contrib {
            int objIdx = 0;
            int secIdx = 0;
            quint32 offsetInOut = 0;
        };
        QVector<Contrib> contribs;
    };

    QVector<BuiltOutSec> outSecs;
    outSecs.reserve(parsedScript.sections.size());
    QHash<QString, quint32> dotSymbols;
    QHash<QString, QString> dotSymbolSections;

    quint64 dot = 0ULL;
    for (const auto &spec : std::as_const(parsedScript.sections)) {
        if (spec.alignBefore > 1U)
            dot = aligned(dot, spec.alignBefore);

        // Pre-scan contributing input parts to determine output section alignment & flags.
        quint32 maxAlign = 1U;
        quint32 outFlags = kShfAlloc;
        bool hasProgbits = false;
        bool hasNobits = false;
        auto inspectPart = [&](int oi, int si) -> bool {
            if (oi < 0 || oi >= objs.size() || si <= 0 || si >= objs.at(oi).sections.size())
                return false;
            const auto &s = objs.at(oi).sections.at(si);
            if (s.type == kShtNull) return true;
            if (s.size > 0U && s.align > maxAlign)
                maxAlign = s.align;
            outFlags |= s.flags;
            if (s.type == kShtNobits) hasNobits = true;
            else if (s.type == kShtProgbits) hasProgbits = true;
            return true;
        };
        for (const auto &st : spec.stmts) {
            if (st.kind == InnerStmt::Kind::ObjInput) {
                if (st.objIdx < 0 || st.objIdx >= objs.size()) return std::nullopt;
                const int si = objs.at(st.objIdx).secByName.value(st.text, -1);
                if (si > 0 && !inspectPart(st.objIdx, si)) return std::nullopt;
            } else if (st.kind == InnerStmt::Kind::WildInput) {
                if (st.text == QLatin1String("COMMON") || st.text == QLatin1String(".sbss") ||
                    st.text == QLatin1String(".scommon"))
                    continue;
                for (int oi = 0; oi < objs.size(); ++oi) {
                    const int si = objs.at(oi).secByName.value(st.text, -1);
                    if (si > 0 && !inspectPart(oi, si)) return std::nullopt;
                }
            }
        }
        if (hasProgbits && hasNobits && !spec.noload)
            return std::nullopt;

        if (spec.hasExplicitAddr) {
            dot = spec.explicitAddr;
        } else {
            dot = aligned(dot, maxAlign);
        }
        if (dot > 0xFFFFFFFFULL) return std::nullopt;
        const quint64 secStart = dot;

        BuiltOutSec bos;
        bos.name = spec.name;
        bos.address = quint32(secStart);
        bos.align = maxAlign;
        bos.type = (spec.noload || (!hasProgbits && hasNobits)) ? kShtNobits : kShtProgbits;
        bos.flags = outFlags;
        const int outSecIdx = int(outSecs.size());

        auto placeInputPart = [&](int oi, int si) -> bool {
            const auto &s = objs.at(oi).sections.at(si);
            if (s.type == kShtNull) return true;
            if (partMap[oi][si].placed) return false;
            const quint32 a = std::max<quint32>(1U, s.align);
            if (s.size > 0U)
                dot = aligned(dot, a);
            if (dot + s.size > 0xFFFFFFFFULL) return false;
            partMap[oi][si] = {true, outSecIdx, quint32(dot)};
            if (s.size > 0U) {
                bos.contribs.append({oi, si, quint32(dot - secStart)});
                dot += s.size;
            }
            return true;
        };

        for (const auto &st : spec.stmts) {
            switch (st.kind) {
            case InnerStmt::Kind::PhasePad:
                dot += (st.num - quint32(dot & 15ULL)) & 15U;
                break;
            case InnerStmt::Kind::DotAdvance:
                dot += st.num;
                break;
            case InnerStmt::Kind::DotSymbol:
                if (dot > 0xFFFFFFFFULL) return std::nullopt;
                dotSymbols.insert(st.text, quint32(dot));
                dotSymbolSections.insert(st.text, spec.name);
                break;
            case InnerStmt::Kind::ObjInput: {
                const int si = objs.at(st.objIdx).secByName.value(st.text, -1);
                if (si > 0 && !placeInputPart(st.objIdx, si)) return std::nullopt;
                break;
            }
            case InnerStmt::Kind::WildInput:
                if (st.text == QLatin1String("COMMON") || st.text == QLatin1String(".sbss") ||
                    st.text == QLatin1String(".scommon"))
                    break;
                for (int oi = 0; oi < objs.size(); ++oi) {
                    const int si = objs.at(oi).secByName.value(st.text, -1);
                    if (si > 0 && !placeInputPart(oi, si)) return std::nullopt;
                }
                break;
            }
        }
        // GNU ld 2.6 merges unplaced zero-sized orphan SHF_ALLOC sections with the same
        // name (e.g. KMC's empty .text/.data with sh_addralign=16 in projected .ob64.*
        // objects) onto the end of the matching output section, advancing dot to align.
        if (dot > secStart) {
            for (int oi = 0; oi < objs.size(); ++oi) {
                const int orphanSi = objs.at(oi).secByName.value(spec.name, -1);
                if (orphanSi <= 0 || partMap[oi][orphanSi].placed)
                    continue;
                const auto &os = objs.at(oi).sections.at(orphanSi);
                if (os.type == kShtNull || (os.flags & kShfAlloc) == 0U || os.size != 0U)
                    continue;
                if (os.align > 1U) {
                    dot = aligned(dot, os.align);
                    if (os.align > bos.align)
                        bos.align = os.align;
                }
                partMap[oi][orphanSi] = {true, outSecIdx, quint32(dot)};
            }
        }
        if (dot > 0xFFFFFFFFULL) return std::nullopt;
        bos.size = quint32(dot - secStart);
        if (bos.size > 0U && bos.type == kShtProgbits) {
            bos.payload = QByteArray(qsizetype(bos.size), '\0');
            char *dst = bos.payload.data();
            for (const auto &c : std::as_const(bos.contribs)) {
                const auto &s = objs.at(c.objIdx).sections.at(c.secIdx);
                if (s.type == kShtProgbits && s.size > 0U) {
                    std::memcpy(dst + c.offsetInOut,
                                objs.at(c.objIdx).bytes->constData() + s.offset,
                                size_t(s.size));
                }
            }
        }
        outSecs.append(std::move(bos));
    }

    // Verify EVERY non-empty SHF_ALLOC input section (other than SHT_NULL & SHT_MIPS_REGINFO) was placed.
    for (int oi = 0; oi < objs.size(); ++oi) {
        const auto &secs = objs.at(oi).sections;
        for (int si = 1; si < secs.size(); ++si) {
            const auto &s = secs.at(si);
            if (s.type == kShtNull || s.type == kShtMipsReginfo) continue;
            if ((s.flags & kShfAlloc) != 0U && s.size > 0U && !partMap[oi][si].placed)
                return std::nullopt;
        }
    }

    // Build global symbol map: script constants + dot symbols + object defined globals + script rel assigns.
    QHash<QString, quint32> globalValues;
    QHash<QString, QString> globalSections;
    QSet<QString> objDefinedGlobals;

    for (const auto &ca : std::as_const(parsedScript.constAssigns)) {
        globalValues.insert(ca.name, ca.value);
        globalSections.insert(ca.name, QStringLiteral("ABS"));
    }
    for (auto it = dotSymbols.cbegin(); it != dotSymbols.cend(); ++it) {
        globalValues.insert(it.key(), it.value());
        globalSections.insert(it.key(), dotSymbolSections.value(it.key(), QStringLiteral("ABS")));
    }

    for (int oi = 0; oi < objs.size(); ++oi) {
        const auto &syms = objs.at(oi).symbols;
        for (int si = 1; si < syms.size(); ++si) {
            const auto &sym = syms.at(si);
            if (sym.binding != 1U || sym.shndx == kShnUndef || sym.name.isEmpty())
                continue;
            quint32 val = 0U;
            QString secName;
            if (sym.shndx == kShnAbs) {
                val = sym.value;
                secName = QStringLiteral("ABS");
            } else {
                const auto &pm = partMap[oi][sym.shndx];
                if (!pm.placed) return std::nullopt;
                val = pm.vma + sym.value;
                secName = outSecs.at(pm.outSecIdx).name;
            }
            if (objDefinedGlobals.contains(sym.name))
                return std::nullopt; // Duplicate global -> let GNU ld report error.
            objDefinedGlobals.insert(sym.name);
            globalValues.insert(sym.name, val);
            globalSections.insert(sym.name, secName);
        }
    }

    // Resolve post-SECTIONS relative symbol expressions (up to 4 passes for chains).
    QVector<ScriptRelAssign> pendingRel = parsedScript.relAssigns;
    for (int pass = 0; pass < 4 && !pendingRel.isEmpty(); ++pass) {
        QVector<ScriptRelAssign> next;
        for (const auto &ra : std::as_const(pendingRel)) {
            auto it = globalValues.constFind(ra.target);
            if (it == globalValues.cend()) {
                next.append(ra);
                continue;
            }
            globalValues.insert(ra.name, it.value() + ra.delta);
            globalSections.insert(ra.name, globalSections.value(ra.target, QStringLiteral("ABS")));
        }
        if (next.size() == pendingRel.size())
            return std::nullopt;
        pendingRel = std::move(next);
    }
    if (!pendingRel.isEmpty())
        return std::nullopt;

    // Apply MIPS ELF32 REL relocations directly into outSecs[].payload.
    for (int oi = 0; oi < objs.size(); ++oi) {
        const auto &obj = objs.at(oi);
        for (auto rit = obj.relsByTargetSec.cbegin(); rit != obj.relsByTargetSec.cend(); ++rit) {
            const int targetSecIdx = rit.key();
            const auto &pm = partMap[oi][targetSecIdx];
            if (!pm.placed) return std::nullopt;
            auto &bos = outSecs[pm.outSecIdx];
            if (bos.type != kShtProgbits) return std::nullopt;
            const quint32 partOffInOut = pm.vma - bos.address;

            QHash<quint32, QVector<quint32>> pendingHi16;
            QHash<quint32, quint32> lastHi16Imm;

            for (const auto &rel : rit.value()) {
                const auto &sym = obj.symbols.at(int(rel.symIdx));
                quint32 S = 0U;
                if (sym.shndx == kShnUndef) {
                    auto git = globalValues.constFind(sym.name);
                    if (git == globalValues.cend())
                        return std::nullopt; // Unresolved symbol -> fallback to ld for exact error.
                    S = git.value();
                } else if (sym.shndx == kShnAbs) {
                    S = sym.value;
                } else {
                    const auto &spm = partMap[oi][sym.shndx];
                    if (!spm.placed) return std::nullopt;
                    S = spm.vma + sym.value;
                }

                const quint32 bufOff = partOffInOut + rel.offset;
                const quint32 P = pm.vma + rel.offset;
                if (quint64(bufOff) + 4ULL > quint64(bos.payload.size()))
                    return std::nullopt;

                switch (rel.type) {
                case kRMips32: {
                    const quint32 w = u32(bos.payload, qsizetype(bufOff));
                    put32(bos.payload, qsizetype(bufOff), S + w);
                    break;
                }
                case kRMips26: {
                    const quint32 w = u32(bos.payload, qsizetype(bufOff));
                    quint32 target = 0U;
                    if (sym.binding == 0U) {
                        target = S + ((w & 0x03FFFFFFU) << 2);
                    } else {
                        const qint32 addend = qint32((w & 0x03FFFFFFU) << 6) >> 4;
                        target = S + quint32(addend);
                    }
                    if (((target ^ (P + 4U)) & 0xF0000000U) != 0U || (target & 3U) != 0U)
                        return std::nullopt;
                    put32(bos.payload, qsizetype(bufOff), (w & 0xFC000000U) | ((target >> 2) & 0x03FFFFFFU));
                    break;
                }
                case kRMipsHi16:
                    pendingHi16[rel.symIdx].append(bufOff);
                    break;
                case kRMipsLo16: {
                    // Reject cross-symbol pending HI16 (defensive guard against binutils 2.6 single-chain quirks).
                    for (auto hit = pendingHi16.cbegin(); hit != pendingHi16.cend(); ++hit) {
                        if (hit.key() != rel.symIdx && !hit.value().isEmpty())
                            return std::nullopt;
                    }
                    const quint32 loW = u32(bos.payload, qsizetype(bufOff));
                    const qint32 loAddend = qint32(qint16(loW & 0xFFFFU));
                    const auto hiList = pendingHi16.take(rel.symIdx);
                    for (const quint32 hiOff : hiList) {
                        const quint32 hiW = u32(bos.payload, qsizetype(hiOff));
                        const quint32 hiImm = hiW & 0xFFFFU;
                        lastHi16Imm.insert(rel.symIdx, hiImm);
                        const quint32 ahl = (hiImm << 16) + quint32(loAddend);
                        const quint32 val = S + ahl;
                        const quint32 hiRes = ((val + 0x8000U) >> 16) & 0xFFFFU;
                        put32(bos.payload, qsizetype(hiOff), (hiW & 0xFFFF0000U) | hiRes);
                    }
                    const quint32 loVal = S + quint32(loAddend);
                    put32(bos.payload, qsizetype(bufOff), (loW & 0xFFFF0000U) | (loVal & 0xFFFFU));
                    break;
                }
                default:
                    return std::nullopt;
                }
            }

            // Any orphan HI16 without a matching LO16 -> fallback to GNU ld.
            for (auto hit = pendingHi16.cbegin(); hit != pendingHi16.cend(); ++hit) {
                if (!hit.value().isEmpty())
                    return std::nullopt;
            }
        }
    }

    // Build output Elf directly in memory (zero ELF serialization/deserialization overhead).
    Elf result;
    qsizetype totalBytes = 0;
    for (const auto &bos : std::as_const(outSecs)) {
        if (bos.size > 0U && bos.type == kShtProgbits)
            totalBytes += bos.payload.size();
    }
    result.bytes.reserve(totalBytes);

    quint32 secIndex = 1U;
    for (const auto &bos : std::as_const(outSecs)) {
        if (bos.size == 0U)
            continue;
        Section s;
        s.name = bos.name;
        s.index = secIndex++;
        s.type = bos.type;
        s.flags = bos.flags;
        s.size = bos.size;
        s.align = bos.align;
        s.address = bos.address;
        if (bos.type == kShtProgbits) {
            s.offset = quint32(result.bytes.size());
            result.bytes.append(bos.payload);
        } else {
            s.offset = 0U;
        }
        result.sections.insert(s.name, s);
    }

    // Populate linked symbols (input globals, named local FUNC/OBJECT symbols, and script globals).
    QSet<QString> emittedGlobals;
    for (int oi = 0; oi < objs.size(); ++oi) {
        const auto &syms = objs.at(oi).symbols;
        for (int si = 1; si < syms.size(); ++si) {
            const auto &sym = syms.at(si);
            if (sym.shndx == kShnUndef || sym.name.isEmpty())
                continue;
            if (sym.binding == 0U && sym.type != 1U && sym.type != 2U)
                continue;
            quint32 val = 0U;
            QString secName;
            if (sym.shndx == kShnAbs) {
                val = sym.value;
                secName = QStringLiteral("ABS");
            } else {
                const auto &pm = partMap[oi][sym.shndx];
                if (!pm.placed) continue;
                val = pm.vma + sym.value;
                secName = outSecs.at(pm.outSecIdx).name;
            }
            result.symbols.append({sym.name, secName, val, sym.size, 0U, int(sym.binding), int(sym.type)});
            if (sym.binding == 1U) {
                emittedGlobals.insert(sym.name);
                if (sym.shndx != kShnAbs)
                    result.defined.insert(sym.name);
            }
        }
    }
    for (auto it = globalValues.cbegin(); it != globalValues.cend(); ++it) {
        if (emittedGlobals.contains(it.key()))
            continue;
        const QString sec = globalSections.value(it.key(), QStringLiteral("ABS"));
        result.symbols.append({it.key(), sec, it.value(), 0U, 0U, 1, 0});
        emittedGlobals.insert(it.key());
        if (sec != QLatin1String("ABS"))
            result.defined.insert(it.key());
    }
    return result;
}

void verifyInProcessLinkParity(const Elf &inProc, const Elf &refLd, const QString &context) {
    for (auto it = refLd.sections.cbegin(); it != refLd.sections.cend(); ++it) {
        const auto &rs = it.value();
        if (!(rs.flags & kShfAlloc) || rs.size == 0U || rs.type == kShtMipsReginfo)
            continue;
        if (!inProc.sections.contains(it.key()))
            throw Error(QString("In-process linker parity mismatch (%1): missing section %2")
                            .arg(context, it.key()));
        const auto &ps = inProc.sections.value(it.key());
        if (ps.address != rs.address || ps.size != rs.size || ps.type != rs.type) {
            throw Error(QString("In-process linker parity mismatch (%1) in %2: "
                                "addr %3 vs %4, size %5 vs %6, type %7 vs %8")
                            .arg(context, it.key(), hex(ps.address), hex(rs.address))
                            .arg(ps.size).arg(rs.size).arg(ps.type).arg(rs.type));
        }
        if (rs.type == kShtProgbits) {
            const auto pBytes = inProc.payload(it.key());
            const auto rBytes = refLd.payload(it.key());
            if (pBytes != rBytes) {
                qsizetype diffAt = 0;
                while (diffAt < pBytes.size() && diffAt < rBytes.size() && pBytes.at(diffAt) == rBytes.at(diffAt))
                    ++diffAt;
                throw Error(QString("In-process linker byte mismatch (%1) in %2 at +0x%3 (vram %4)")
                                .arg(context, it.key())
                                .arg(diffAt, 0, 16)
                                .arg(hex(rs.address + quint32(diffAt))));
            }
        }
    }
    QHash<QString, QPair<QString, quint32>> inGlobals;
    for (const auto &s : inProc.symbols)
        if (s.binding != 0 && !s.name.isEmpty())
            inGlobals.insert(s.name, {s.section, s.value});
    for (const auto &s : refLd.symbols) {
        if (s.binding == 0 || s.name.isEmpty() || s.section.isEmpty())
            continue;
        auto it = inGlobals.constFind(s.name);
        if (it == inGlobals.cend() || it->second != s.value) {
            throw Error(QString("In-process linker global symbol mismatch (%1) for %2: got %3 expected %4")
                            .arg(context, s.name,
                                 it == inGlobals.cend() ? QString("<missing>") : hex(it->second),
                                 hex(s.value)));
        }
    }
}

} // namespace lordly::shift
