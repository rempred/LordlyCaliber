#include "rebuild/shiftable_internal.h"
#include "rebuild/shiftable_inprocess_linker.h"
#include "rebuild/elf_linker.h"
#include <QCryptographicHash>
#include <QMutexLocker>
#include <QRegularExpression>
#include <algorithm>
#include <utility>

namespace lordly::shift {
namespace {
void require(bool ok, const QString &label) {
    if (!ok) throw Error("Invalid MIPS ELF " + label);
}
bool powerOfTwo(quint32 n) { return n && !(n & (n - 1)); }
QString stringAt(const QByteArray &strings, quint32 at) {
    const auto end = strings.indexOf('\0', at);
    require(at < strings.size() && end >= at, "string table");
    return QString::fromLatin1(strings.constData() + at, end - at);
}
bool validName(const QString &name) {
    static const QRegularExpression re("^[A-Za-z_.$][A-Za-z_0-9.$]*$");
    return re.match(name).hasMatch();
}
}

Elf::Elf(QByteArray data, bool linked, bool projected, bool allowSplitText) : bytes(std::move(data)) {
    const auto &b = bytes;
    require(b.size() >= 52 && b.first(7) == QByteArray::fromHex("7f454c46010201") &&
            u16(b, 16) == (linked ? 2 : 1) && u16(b, 18) == 8 && u32(b, 20) == 1 &&
            u16(b, 40) == 52 && u16(b, 46) == 40 && !(u32(b, 36) & 6) &&
            (linked || (!u32(b, 24) && !u32(b, 28) && !u16(b, 44))), "header or PIC flags");
    const auto table = u32(b, 32);
    if (linked) {
        require(!u16(b, 44) || (u16(b, 42) == 32 && u32(b, 28) >= 52 &&
                quint64(u32(b, 28)) + quint64(u16(b, 44)) * 32 <= quint64(b.size())), "program headers");
    }
    const int count = u16(b, 48), strings = u16(b, 50);
    require(table >= 52 && !(table % 4) && table + quint64(count) * 40 <= quint64(b.size()) &&
            strings > 0 && strings < count, "directory");
    auto read = [&](quint32 offset, quint32 size) {
        require(quint64(offset) + size <= quint64(b.size()), "data bounds");
        return b.mid(offset, size);
    };
    const auto sh = table + strings * 40;
    require(u32(b, sh + 4) == 3, "section names");
    const auto labels = read(u32(b, sh + 16), u32(b, sh + 20));
    QVector<QString> byIndex(count);
    QVector<QPair<quint32, quint32>> intervals{{0,52}, {table, table + count * 40}};
    for (int i = 1; i < count; ++i) {
        const auto h = table + 40 * i;
        Section s{stringAt(labels, u32(b, h)), h, quint32(i), u32(b, h + 4), u32(b, h + 8),
                  u32(b, h + 16), u32(b, h + 20), u32(b, h + 32), u32(b, h + 12)};
        const auto &n = s.name;
        require(s.type && !(s.flags & 0x10000000U) && validName(n) && !sections.contains(n) && (!s.align || powerOfTwo(s.align)) &&
                s.align <= 65536 && (linked || !s.address) && quint64(s.address) + s.size <= 0xffffffffULL,
                "section " + n);
        if (s.type != 8 && s.size) {
            require(quint64(s.offset) + s.size <= quint64(b.size()), "section bounds " + n);
            intervals.append({s.offset, s.offset + s.size});
        }
        if (n == ".rodata" && s.flags == 1 && !linked) {
            s.flags = 2;
            put32(bytes, h + 8, 2);
        }
        if (n == ".reginfo" && projected) {
            require(s.type == 0x70000006 && s.size == 24, n);
        } else if (n == ".text" || n == ".rodata" || n == ".data" || n == ".bss") {
            const quint32 flags = n == ".text" ? 6 : n == ".rodata" ? 2 : 3;
            require(s.type == (n == ".bss" ? 8U : 1U) && (!s.size || (s.flags == flags && s.align)), n);
        } else if ((allowSplitText || linked) && n.startsWith(".text.")) {
            require(s.type == 1U && (!s.size || (s.flags == 6U && s.align)), n);
        } else if (projected && n.startsWith(".ob64.")) {
            require(s.type == 1 && (s.flags == 2 || s.flags == 3 || s.flags == 6), n);
        } else {
            require(!(s.flags & 7) && s.type != 4 && !n.startsWith(".got") && !n.startsWith(".sdata") &&
                    !n.startsWith(".sbss") && !n.startsWith(".lit") && n != ".dynamic", "unsupported section " + n);
        }
        byIndex[i] = n;
        sections.insert(n, s);
    }
    std::sort(intervals.begin(), intervals.end());
    for (int i = 1; i < intervals.size(); ++i)
        require(intervals[i-1].second <= intervals[i].first, "overlapping sections");
    const auto st = sections.value(".symtab");
    require(st.type == 2 && st.size >= 16 && !(st.size % 16) && u32(b, st.header + 36) == 16 &&
            sections.value(".strtab").type == 3 && u32(b, st.header + 24) == sections.value(".strtab").index,
            "symbol table");
    const auto names = payload(".strtab");
    for (quint32 i = 0; i < st.size; i += 16) {
        const auto at = st.offset + i;
        const int index = u16(b, at + 14), info = u8(b, at + 12);
        Symbol sym{stringAt(names, u32(b, at)), {}, u32(b, at + 4), u32(b, at + 8), at, info >> 4, info & 15};
        require(sym.binding <= 1 && sym.type <= 4 && !u8(b, at + 13), "symbol attributes " + sym.name);
        if (index == 0xfff2) {
            require(!linked && sym.binding && sym.type == 1 && sym.size && powerOfTwo(sym.value), "COMMON " + sym.name);
            sym.section = "COMMON";
        } else if (index == 0xfff1) {
            sym.section = "ABS";
        } else if (index) {
            require(index < count, "symbol index");
            sym.section = byIndex[index];
            const auto section = sections.value(sym.section);
            if (!linked) require(quint64(sym.value) + sym.size <= section.size, "symbol range " + sym.name);
        }
        if (sym.binding && !sym.name.isEmpty()) {
            require(validName(sym.name) && sym.name != "_gp" && sym.name != "_GLOBAL_OFFSET_TABLE_", sym.name);
            if (index && index != 0xfff1) {
                require(!defined.contains(sym.name), "duplicate global " + sym.name);
                defined.insert(sym.name);
            }
        }
        symbols.append(sym);
    }
    for (const auto &s : std::as_const(sections)) {
        if (s.type != 9) continue;
        const auto index = u32(b, s.header + 28);
        require(!linked && s.size % 8 == 0 && u32(b, s.header + 36) == 8 &&
                u32(b, s.header + 24) == st.index && index && index < quint32(count), "REL table");
        const auto target = sections.value(byIndex[index]);
        require(s.name == ".rel" + target.name && target.type == 1 && (target.flags & 2), "REL target");
        QSet<quint32> seen;
        for (quint32 i = 0; i < s.size; i += 8) {
            const auto offset = u32(b, s.offset + i), info = u32(b, s.offset + i + 4);
            const auto type = info & 255, symbol = info >> 8;
            require(symbol && symbol < symbols.size() && !(offset % 4) && quint64(offset) + 4 <= target.size &&
                    !seen.contains(offset) && (type == 2 || type == 4 || type == 5 || type == 6),
                    "unsupported relocation in " + target.name);
            seen.insert(offset);
            const auto &sym = symbols.at(symbol);
            if (sym.section.isEmpty()) {
                require(sym.binding && !sym.name.isEmpty(), "undefined symbol");
                refs.insert(sym.name);
            }
            relocations.append({target.name, sym.section, sym.name, offset, type});
        }
    }
}

QByteArray Elf::payload(const QString &name) const {
    const auto s = sections.value(name);
    return s.type == 8 ? QByteArray() : bytes.mid(s.offset, s.size);
}

// The old assembler pads native sections to 16 bytes. Lower only the ELF
// placement alignment, never the alignment requirements of a new object.
bool Elf::fit(const QJsonObject &producer, const QMap<QString, InPlaceSlot> &unitSlots,
              const QSet<QString> &fixed, const QVector<QPair<quint32, quint32>> &pinnedVrams,
              bool allowRodataOverflow) {
    if (!(defined - names(producer["definedGlobals"])).isEmpty()) return false;
    if (allowRodataOverflow) {
        for (const auto &sym : std::as_const(symbols))
            if (sym.binding != 0 && sym.section == ".rodata") return false;
    }
    const auto contract = producer["bssContract"].toObject();
    QMap<QString, QJsonObject> common, original;
    for (const auto &v : producer["symbols"].toArray())
        original.insert(v.toObject()["name"].toString(), v.toObject());
    for (const auto &v : contract["commonSymbols"].toArray())
        common.insert(v.toObject()["symbol"].toString(), v.toObject());
    auto isPinned = [&](const QString &sec, quint32 origOff, quint32 origSize) {
        if (pinnedVrams.isEmpty() || sec == ".bss") return false;
        const auto slot = unitSlots.value(sec);
        if (!slot.bytes) return false;
        const quint64 symStart = quint64(slot.vramStart) + origOff;
        const quint64 symEnd = symStart + std::max<quint32>(origSize, 1U);
        for (const auto &[pStart, pBytes] : pinnedVrams)
            if (pStart < symEnd && quint64(pStart) + pBytes > symStart)
                return true;
        return false;
    };
    for (const auto &sym : std::as_const(symbols)) {
        if (sym.section != "COMMON") {
            if (!sym.size || (sym.type != 1 && sym.type != 2)) continue;
            const auto before = original.value(sym.name);
            if (before.isEmpty() || before["section"] != sym.section ||
                (sym.type == 1 && sym.size > number(before["size"])) ||
                (sym.section == ".bss" && sym.value != number(before["offset"])) ||
                (sym.binding != 0 && sym.section == ".rodata" && sym.value != number(before["offset"])) ||
                (sym.binding != 0 && sym.value != number(before["offset"]) &&
                 (fixed.contains(sym.name) || isPinned(sym.section, number(before["offset"]), number(before["size"])))))
                return false;
            continue;
        }
        const auto spec = common.take(sym.name);
        if (spec.isEmpty() || sym.size != number(spec["bytes"]) || sym.value != number(spec["align"])) return false;
        put32(bytes, sym.at + 4, number(spec["vram"]));
        put16(bytes, sym.at + 14, 0xfff1);
    }
    if (!common.isEmpty()) return false;
    const auto bss = sections.value(".bss");
    if (bss.size && (bss.size > number(contract["staticBytes"]) ||
                     number(contract["staticBaseNumber"]) % bss.align)) return false;
    for (const auto &name : {QString(".text"), QString(".rodata"), QString(".data")}) {
        auto s = sections.value(name);
        if (!s.size) continue;
        if (allowRodataOverflow && name == ".rodata") continue;
        const auto slot = unitSlots.value(name);
        if (!slot.bytes) return false;
        const auto start = slot.vramStart, available = slot.bytes;
        if (s.align > slot.align && start % s.align) return false;
        if (s.size > available) {
            if (s.size > aligned(available) || payload(name).mid(available) != QByteArray(s.size - available, 0))
                return false;
            for (const auto &sym : std::as_const(symbols))
                if (sym.section == name && (sym.value >= available || sym.value + sym.size > available)) return false;
            for (const auto &r : std::as_const(relocations))
                if (r.section == name && r.offset + 4 > available) return false;
            s.size = available;
            put32(bytes, s.header + 20, s.size);
        }
        while (start % s.align) s.align >>= 1;
        put32(bytes, s.header + 32, s.align);
        sections[name] = s;
    }
    return true;
}

void truncateFunctionSectionForPreservedLive(QByteArray &elfBytes, const QString &secName) {
    Elf e(elfBytes, false, false, true);
    const auto sec = e.sections.value(secName);
    if (!sec.index)
        return;
    const quint32 newSize = std::min<quint32>(sec.size, 4U);
    put32(elfBytes, sec.header + 20, newSize);
    if (const auto rel = e.sections.value(".rel" + secName); rel.index)
        put32(elfBytes, rel.header + 20, 0U);
    const auto st = e.sections.value(".symtab");
    if (st.index) {
        for (quint32 i = 0; i < st.size; i += 16) {
            const auto at = st.offset + i;
            if (u16(elfBytes, at + 14) == sec.index) {
                put32(elfBytes, at + 4, 0U);
                put32(elfBytes, at + 8, 0U);
            }
        }
    }
}

QByteArray Build::strip(const QString &dir, const QString &inName, const QString &outName) const {
    compiler.run("mips-kmc-elf-objcopy.exe", {"--remove-section=.reginfo", "--remove-section=.pdr",
                 "--remove-section=.comment", "--remove-section=.note", inName, outName}, dir);
    return readBuildFile(dir + "/" + outName);
}

QByteArray Build::retained(const QString &scope, const QSet<QString> &defined, bool includeBss) const {
    const auto meta = cat.metadata.value(scope);
    Addresses exports;
    for (const auto &name : cat.fixed)
        if (!defined.contains(name) && !cat.boundaries.contains(name)) exports[name] = cat.fallback.value(name);
    for (auto it = callers.cbegin(); it != callers.cend(); ++it) {
        if (defined.contains(it.key()) || cat.boundaries.contains(it.key())) continue;
        for (const auto &caller : it.value()) {
            if (cat.coexist(scope, cat.unitScope.value(caller))) {
                exports.insert(it.key(), cat.fallback.value(it.key()));
                break;
            }
        }
    }

    QCryptographicHash keyHash(QCryptographicHash::Sha256);
    keyHash.addData(scope.toUtf8());
    keyHash.addData(QByteArrayView(includeBss ? "\1" : "\0", 1));
    for (auto it = exports.cbegin(); it != exports.cend(); ++it) {
        keyHash.addData(it.key().toUtf8());
        keyHash.addData(QByteArrayView("=", 1));
        const quint32 v = it.value();
        keyHash.addData(QByteArrayView(reinterpret_cast<const char *>(&v), sizeof(v)));
    }
    const QByteArray cacheKey = keyHash.result();
    {
        QMutexLocker lock(&retainedCacheMutex_);
        auto it = retainedCache_.constFind(cacheKey);
        if (it != retainedCache_.cend())
            return it.value();
    }

    QByteArray dataBytes;
    quint32 bssBytes = 0U;
    QVector<RetainedElfSymbol> elfSymbols;
    QStringList lines;
    const bool disableInProc = qEnvironmentVariableIntValue("LORDLY_DISABLE_INPROCESS_LINKER") != 0;
    const bool verifyParity = qEnvironmentVariableIntValue("LORDLY_VERIFY_INPROCESS_LINKER") != 0;
    const bool buildAsm = disableInProc || verifyParity;

    int serial = 0;
    for (bool bss : {false, true}) {
        if (bss && !includeBss) continue;
        const auto ranges = meta[bss ? "unownedBss" : "unclaimed"].toArray();
        if (ranges.isEmpty()) continue;
        struct RetainedSlice {
            quint32 begin = 0, size = 0, romStart = 0;
            QVector<QPair<QString, quint32>> rangeExports;
        };
        QVector<RetainedSlice> pending;
        for (const auto &v : ranges) {
            const auto r = v.toObject();
            const auto begin = number(r["vramStart"]), size = number(r["bytes"]);
            QVector<QPair<QString, quint32>> rangeExports;
            for (auto it = exports.cbegin(); it != exports.cend(); ++it) {
                if (it.value() >= begin && it.value() < begin + size)
                    rangeExports.append({it.key(), it.value() - begin});
            }
            // Skip pure inter-section zero alignment padding that has no live symbol references.
            if (!bss && rangeExports.isEmpty()) {
                const auto pos = number(r["romStart"]);
                if (pos + size <= quint32(retail.size()) &&
                    retail.mid(pos, size) == QByteArray(size, 0))
                    continue;
            }
            pending.append({begin, size, bss ? 0U : number(r["romStart"]), std::move(rangeExports)});
        }
        if (pending.isEmpty()) continue;
        // Preserve strictly ascending retail VRAM order (never reorder slices out of order)
        // while keeping exact retail phase modulo 16 for every slice and interior symbol.
        std::sort(pending.begin(), pending.end(),
                  [](const RetainedSlice &a, const RetainedSlice &b) { return a.begin < b.begin; });
        QStringList sectionLines;
        quint32 dot = 0;
        for (const auto &slice : std::as_const(pending)) {
            const quint32 pad = (slice.begin - dot) & 15U;
            const auto label = ".Lret" + QString::number(serial++);
            if (pad) {
                if (buildAsm) sectionLines << ".space " + QString::number(pad);
                if (!bss) dataBytes.append(QByteArray(qsizetype(pad), '\0'));
            }
            const quint32 sliceBase = dot + pad;
            if (buildAsm) sectionLines << label + ":";
            for (const auto &[name, offset] : std::as_const(slice.rangeExports)) {
                require(validName(name), "retained label");
                elfSymbols.append({name, bss, sliceBase + offset});
                if (buildAsm) {
                    sectionLines << ".globl " + name << ".type " + name + ",@object"
                                 << ".set " + name + ", " + label + " + " + QString::number(offset);
                }
            }
            if (bss) {
                if (buildAsm) sectionLines << ".space " + QString::number(slice.size);
            } else {
                const auto pos = slice.romStart;
                dataBytes.append(retail.constData() + pos, qsizetype(slice.size));
                if (buildAsm) {
                    for (quint32 i = 0; i < slice.size; i += 16) {
                        QStringList bytes;
                        for (auto j = i; j < std::min(slice.size, i + 16); ++j) bytes << hex(u8(retail, pos + j));
                        sectionLines << ".byte " + bytes.join(',');
                    }
                }
            }
            dot = sliceBase + slice.size;
        }
        if (bss) bssBytes = dot;
        if (buildAsm && !sectionLines.isEmpty()) {
            lines << (bss ? ".section .bss,\"aw\",@nobits" : ".data") << ".balign 16";
            lines << sectionLines;
        }
    }

    QByteArray out;
    if (!dataBytes.isEmpty() || bssBytes > 0U || !elfSymbols.isEmpty()) {
        if (!disableInProc) {
            out = synthesizeRetainedElf(dataBytes, bssBytes, elfSymbols);
            if (verifyParity) {
                const QString dir = nextWorkSubdir();
                writeTempFile(dir + "/source.s", (lines.join('\n') + '\n').toLatin1());
                compiler.run("mips-kmc-elf-as.exe", {"-G","0","-mips3","-mabi=32","-force-n64align","-EB",
                                                     "-o","source.o","source.s"}, dir);
                const QByteArray ref = strip(dir);
                const Elf synElf(out), refElf(ref);
                if (synElf.payload(".data") != refElf.payload(".data") ||
                    synElf.sections.value(".bss").size != refElf.sections.value(".bss").size)
                    throw Error("Synthesized retained() section mismatch in " + scope);
                QHash<QString, QPair<QString, quint32>> synSyms;
                for (const auto &s : synElf.symbols)
                    if (s.binding) synSyms.insert(s.name, {s.section, s.value});
                for (const auto &s : refElf.symbols) {
                    if (!s.binding) continue;
                    const auto got = synSyms.value(s.name);
                    if (got.first != s.section || got.second != s.value)
                        throw Error("Synthesized retained() symbol mismatch in " + scope + ": " + s.name);
                }
            }
        } else {
            const QString dir = nextWorkSubdir();
            writeTempFile(dir + "/source.s", (lines.join('\n') + '\n').toLatin1());
            compiler.run("mips-kmc-elf-as.exe", {"-G","0","-mips3","-mabi=32","-force-n64align","-EB",
                                                 "-o","source.o","source.s"}, dir);
            out = strip(dir);
        }
    }

    QMutexLocker lock(&retainedCacheMutex_);
    retainedCache_.insert(cacheKey, out);
    return out;
}
} // namespace lordly::shift
