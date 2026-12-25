#include "rebuild/shiftable_internal.h"
#include "rebuild/elf_linker.h"
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QThreadPool>
#include <QtConcurrent/QtConcurrentMap>
#include <algorithm>
#include <exception>
#include <utility>
#include <vector>

namespace lordly::shift {
namespace {
QByteArray libraryFile(const QString &path, const QJsonValue &hash) {
    const auto bytes = readBuildFile(":/game/accepted/library/" + path);
    if (sha256(bytes) != hash.toString().toLower().toLatin1()) throw Error("Changed producer input " + path);
    return bytes;
}
QStringList ordered(const QSet<QString> &set) {
    auto keys = set.values();
    keys.sort();
    return keys;
}
QString permission(const QString &section) {
    return section == ".text" ? "rx" : section == ".rodata" ? "r" : "rw";
}
}

QByteArray Build::compile(const QString &unit, bool caller) const {
    const auto p = cat.units.value(unit), plan = p["projectedCaller"].toObject();
    if (caller && edits.contains(unit)) throw Error("Cannot project edited assembly for " + unit);
    const auto original = libraryFile(unit, p["sourceSha256"]);
    const auto source = edits.value(unit, original);
    QMap<QString,QByteArray> headers;
    QJsonObject overrideDigests;
    for (const auto &v : p["headers"].toArray()) {
        const auto h = v.toObject();
        const auto path = h["path"].toString();
        if (!caller && headerOverrides.contains(path)) {
            const auto &ov = headerOverrides.value(path);
            headers[path] = ov;
            overrideDigests[path] = QString::fromLatin1(sha256(ov));
        } else {
            headers[path] = libraryFile(path, h["sha256"]);
        }
    }
    QJsonObject recipe{{"mode",caller ? "projected-v1" : "raw-v1"},{"profile",p["compilerProfile"]},
        {"fingerprint",QString::fromLatin1(cat.fingerprint)},{"headers",p["headers"]},
        {"cc1",plan["cc1"]},{"assembler",plan["assemble"]},{"cpp","-P -undef -nostdinc mips3 big-endian v1"},
        {"projection",caller ? plan["objectSha256"] : QJsonValue()}};
    if (!overrideDigests.isEmpty()) recipe["headerOverrides"] = overrideDigests;
    const auto key = compiler.cache_.key(source, QJsonDocument(recipe).toJson(QJsonDocument::Compact));
    auto object = compiler.cache_.load(key, {"object"}).value("object");
    const bool miss = object.isEmpty();
    if (miss) {
        QTemporaryDir dir;
        if (!dir.isValid()) throw Error("Cannot stage " + unit);
        for (auto i = headers.cbegin(); i != headers.cend(); ++i) {
            const auto file = dir.filePath(i.key());
            if (!QDir().mkpath(QFileInfo(file).absolutePath())) throw Error("Cannot stage header " + i.key());
            atomicWrite(file, *i);
        }
        atomicWrite(dir.filePath("source.c"), source);
        object = compiler.buildProducerObject(dir.path(), plan, caller);
        if (!caller) object = strip(dir.path());
    }
    if (caller && sha256(object) != plan["objectSha256"].toString().toLower().toLatin1())
        throw Error("Unauthenticated projected caller " + unit);
    const Elf checked(object, false, caller);
    if (miss) compiler.cache_.store(key, {{"object",object}});
    return object;
}

void Build::prepare(const QStringList &units, bool caller) {
    auto &objects = caller ? projected : raw;
    struct Job { QString unit; QByteArray bytes; std::exception_ptr error; };
    std::vector<Job> jobs;
    for (const auto &unit : units) if (!objects.contains(unit)) jobs.push_back({unit,{},{}});
    if (jobs.empty()) return;
    QThreadPool pool;
    const int threads = std::clamp(pool.maxThreadCount(), 1, 12);
    pool.setMaxThreadCount(threads);
    const int total = int(jobs.size());
    int completed = 0;
    if (progress)
        progress(QString("Compiling %1 shiftable C unit(s)").arg(total), 0, total);
    for (int start = 0; start < total; start += threads) {
        const int end = std::min(total, start + threads);
        std::vector<Job *> batch;
        batch.reserve(size_t(end - start));
        for (int i = start; i < end; ++i) batch.push_back(&jobs[size_t(i)]);
        QtConcurrent::blockingMap(&pool, batch, [&](Job *job) {
            try { job->bytes = compile(job->unit, caller); }
            catch (...) { job->error = std::current_exception(); }
        });
        completed = end;
        if (progress)
            progress(QString("Compiled %1 of %2 shiftable C unit(s)").arg(completed).arg(total), completed, total);
    }
    for (const auto &job : jobs) {
        if (job.error) std::rethrow_exception(job.error);
        objects.insert(job.unit, job.bytes);
        producerHashes[job.unit] = edits.contains(job.unit) ? sha256(edits.value(job.unit)) :
            cat.units.value(job.unit)["sourceSha256"].toString().toLower().toLatin1();
    }
}

Elf Build::linkObjects(const QVector<QByteArray> &objects, const QString &script) const {
    QTemporaryDir dir;
    if (!dir.isValid()) throw Error("Cannot stage MIPS link");
    QStringList args{"-EB","-m","elf32bmip","-T","scope.ld","-o","scope.elf"};
    int index = 0;
    for (const auto &bytes : objects) {
        const auto path = "u" + QString::number(index++) + ".o";
        atomicWrite(dir.filePath(path), bytes);
        args << path;
    }
    atomicWrite(dir.filePath("scope.ld"), script.toLatin1());
    compiler.run("mips-kmc-elf-ld.exe", args, dir.path());
    return Elf(readBuildFile(dir.filePath("scope.elf")), true, true);
}

QString Build::assignments(Output &out, const QSet<QString> &undefined, const Addresses &external,
                           const QJsonObject &bindings) const {
    QString script;
    for (const auto &name : ordered(undefined)) {
        const auto value = external.value(name, bindings.contains(name) ? number(bindings[name]) : cat.fallback.value(name));
        if (!value && !cat.fallback.contains(name) && !external.contains(name))
            throw Error("Unresolved MIPS symbol " + name);
        script += name + " = " + hex(value) + ";\n";
        out.imports[name] = value;
    }
    return script;
}

void Build::collect(Output &out, const Elf &input, const Elf &linked, const QString &unit, const Addresses &base,
                    bool rodataInOverflow) {
    Addresses exports;
    for (const auto &s : linked.symbols) if (s.binding) exports.insert(s.name, s.value);
    const auto producer = cat.units.value(unit);
    const auto aliases = producer["aliases"].toObject();
    auto publish = [&](const QString &name, const QString &section, quint32 address, quint32 size,
                       const QString &binding, quint32 original) {
        if (binding != "LOCAL" && address != original) out.moved[name] = address;
        QByteArray digest;
        if (section != ".bss") {
            const auto part = linked.sections.value(section);
            if (address < part.address || quint64(address) + size > quint64(part.address) + part.size)
                throw Error("Symbol extends outside linked section " + name);
            digest = sha256(linked.bytes.mid(part.offset + (address - part.address), size));
        }
        if (rodataInOverflow && section == ".rodata") {
            out.overflowSymbols.append({"overflow:arena", unit, name, binding, section, permission(section), original, address, 0, size, digest});
        } else {
            out.symbols.append({out.scope.id, unit, name, binding, section, permission(section), original, address, 0, size, digest});
        }
    };
    for (const auto &s : input.symbols) {
        if (s.section.isEmpty() || s.section == "ABS") continue;
        if (!s.binding) {
            if (!s.size || s.name.isEmpty() || (s.type != 1 && s.type != 2)) continue;
            const auto address = base.value(s.section) + s.value;
            const auto match = std::find_if(linked.symbols.begin(), linked.symbols.end(), [&](const auto &sym) {
                return !sym.binding && sym.name == s.name && sym.value == address && sym.section == s.section;
            });
            if (match == linked.symbols.end()) throw Error("Unexpected local symbol offset for " + s.name);
            quint32 original = 0;
            const auto slot = producer["slots"].toObject()[s.section].toObject();
            const auto startVal = s.section == ".bss" ? producer["bssContract"].toObject()["staticBaseNumber"] :
                                                        slot["vramStart"];
            const auto fallbackSlot = cat.inPlaceSlots.value(unit).value(s.section);
            const bool hasStart = startVal.isDouble() || (s.section != ".bss" && fallbackSlot.bytes != 0);
            const quint32 baseStart = startVal.isDouble() ? number(startVal) : fallbackSlot.vramStart;
            for (const auto &v : producer["symbols"].toArray()) {
                const auto sym = v.toObject();
                if (hasStart && sym["name"] == s.name && sym["section"] == s.section)
                    original = baseStart + number(sym["offset"]);
            }
            publish(s.name, s.section, address, s.size, "LOCAL", original);
            continue;
        }
        const auto value = exports.value(s.name);
        const bool common = s.section == "COMMON";
        if (!value || (common ? value % s.value != 0 : !base.contains(s.section) || value != base.value(s.section) + s.value))
            throw Error("Unexpected linked symbol offset for " + s.name);
        const auto section = common ? QString(".bss") : s.section;
        publish(s.name, section, value, s.size, common ? "COMMON" : "GLOBAL", cat.fallback.value(s.name));
        for (auto i = aliases.begin(); i != aliases.end(); ++i) {
            const auto a = i->toObject();
            if (a["symbol"] != s.name || input.defined.contains(i.key())) continue;
            const auto delta = number(a["offset"]);
            if (delta > s.size) throw Error("Removed physical entry inside " + s.name);
            publish(i.key(), section, value + delta, s.size - delta, "ALIAS", cat.fallback.value(i.key()));
        }
    }
    for (const auto &rel : input.relocations) {
        if (rodataInOverflow && rel.section == ".rodata") continue;
        const auto addr = base.value(rel.section) + rel.offset;
        const auto s = linked.sections.value(rel.section);
        if (addr < s.address || quint64(addr) + 4 > quint64(s.address) + s.size)
            throw Error("Missing linked relocation site in " + unit);
        out.words[addr] = u32(linked.bytes, s.offset + (addr - s.address));
    }
}

// Reuse only the authenticated caller's section placements and metadata.
// GNU ld applies REL arithmetic. Each changed word must have a matching
// undefined-symbol relocation to an address that actually changed.
void Build::rebind(Output &out, const QString &unit, const Addresses &movedExternal,
                   const Addresses &waveCExternal) {
    const auto p = cat.units.value(unit), plan = p["projectedCaller"].toObject();
    auto bytes = projected.value(unit);
    const Elf input(bytes, false, true);
    projectTuObject(bytes, plan);
    const auto script = plan["script"].toString();
    const auto split = script.indexOf("SECTIONS {");
    if (split < 0) throw Error("Missing projected placement script");
    Addresses combined = waveCExternal;
    for (auto it = movedExternal.cbegin(); it != movedExternal.cend(); ++it)
        combined[it.key()] = it.value();
    const auto linked = linkObjects({bytes}, assignments(out, input.refs, combined, p["bindings"].toObject()) + script.mid(split));
    const auto addresses = plan["sections"].toObject();
    for (const auto &sym : linked.symbols) {
        if (!sym.binding || !sym.size || !input.defined.contains(sym.name) || sym.section == "ABS") continue;
        const auto section = linked.sections.value(sym.section);
        if (sym.value != cat.fallback.value(sym.name) || sym.value < section.address ||
            quint64(sym.value) + sym.size > quint64(section.address) + section.size)
            throw Error("Unexpected projected symbol position for " + sym.name);
        const auto digest = sha256(linked.bytes.mid(section.offset + (sym.value - section.address), sym.size));
        out.symbols.append({out.scope.id, unit, sym.name, "GLOBAL", sym.section, permission(sym.section),
                            sym.value, sym.value, 0, sym.size, digest});
    }
    QMap<QString, QMap<quint32, bool>> permitted; // offset -> true if movedExternal, false if waveC-only
    for (const auto &r : input.relocations) {
        if (!r.target.isEmpty() || !combined.contains(r.symbol)) continue;
        QString name = r.section;
        if (name == plan["text"].toString()) name = ".text";
        else if (name.endsWith(".data")) name = ".data";
        else if (name.endsWith(".rodata")) name = ".rodata";
        const bool isMoved = movedExternal.contains(r.symbol);
        permitted[name][r.offset] = permitted[name].value(r.offset, false) || isMoved;
    }
    for (const auto &v : plan["parts"].toArray()) {
        const auto part = v.toObject();
        const auto name = part["section"].toString();
        const auto section = linked.sections.value(name);
        const auto pos = number(part["start"]), offset = number(part["offset"]), size = number(part["size"]);
        if (section.address != number(addresses[name]) || quint64(offset) + size > section.size)
            throw Error("Invalid projected caller section in " + unit);
        const auto block = linked.bytes.mid(section.offset + offset, size);
        for (quint32 i = 0; i < size;) {
            if (i % 4 == 0 && i + 4 <= size && permitted[name].contains(offset + i)) {
                const bool isMoved = permitted[name].take(offset + i);
                const auto word = u32(block, i);
                if (isMoved) {
                    out.words[number(part["address"]) + i] = word;
                    if (word != u32(retail, pos + i)) out.writes.append({pos + i, block.mid(i, 4)});
                } else if (liveImage && word != u32(*liveImage, pos + i)) {
                    bool protectedWaveC = false;
                    for (const auto &r : std::as_const(fixedRomWriteRanges)) {
                        if (qsizetype(pos + i) >= r.begin && qsizetype(pos + i) < r.end) {
                            protectedWaveC = true;
                            break;
                        }
                    }
                    if (protectedWaveC) {
                        for (const auto &r : std::as_const(supersedableRanges)) {
                            if (qsizetype(pos + i) >= r.begin && qsizetype(pos + i) < r.end) {
                                protectedWaveC = false;
                                break;
                            }
                        }
                    }
                    if (!protectedWaveC) {
                        out.words[number(part["address"]) + i] = word;
                        out.writes.append({pos + i, block.mid(i, 4)});
                    }
                }
                i += 4;
            } else {
                if (block.at(i) != retail.at(pos + i)) throw Error("Unexpected projected caller difference in " + unit);
                ++i;
            }
        }
    }
    for (const auto &remaining : std::as_const(permitted))
        if (!remaining.isEmpty()) throw Error("Unmapped projected caller relocation in " + unit);
}

bool Build::tryLinkScopeInPlace(Output &out, const Addresses &movedExternal, bool useOverflow) {
    const auto id = out.scope.id;
    if (forced.contains(id) || out.scope.start != cat.retail.value(id).start) return false;
    const auto waveC = waveCExternalForScope(id);
    Addresses combined = waveC;
    for (auto it = movedExternal.cbegin(); it != movedExternal.cend(); ++it)
        combined[it.key()] = it.value();
    auto inSupersedable = [&](qsizetype pos) {
        for (const auto &r : std::as_const(supersedableRanges))
            if (pos >= r.begin && pos < r.end) return true;
        return false;
    };
    auto inFixedRomWrite = [&](qsizetype pos) {
        for (const auto &r : std::as_const(fixedRomWriteRanges))
            if (pos >= r.begin && pos < r.end) return true;
        return false;
    };
    QStringList callersToBuild;
    QStringList scopeUnits = cat.byScope.value(id);
    QMap<QString, QSet<QString>> intraDeps;
    for (const auto &unit : std::as_const(scopeUnits)) {
        if (!edits.contains(unit)) continue;
        for (const auto &sym : refs.value(unit)) {
            if (cat.fallback.contains(sym)) continue;
            const auto prov = symbolProviders.value(sym);
            if (!prov.isEmpty() && prov != unit && edits.contains(prov) &&
                cat.units.value(prov)["scope"].toString() == id)
                intraDeps[unit].insert(prov);
        }
    }
    if (!intraDeps.isEmpty()) {
        for (int iter = 0; iter < scopeUnits.size(); ++iter) {
            bool swapped = false;
            for (int i = 0; i < scopeUnits.size(); ++i) {
                const auto &deps = intraDeps.value(scopeUnits[i]);
                for (int j = i + 1; j < scopeUnits.size(); ++j) {
                    if (deps.contains(scopeUnits[j])) {
                        const QString prov = scopeUnits.takeAt(j);
                        scopeUnits.insert(i, prov);
                        swapped = true;
                        break;
                    }
                }
                if (swapped) break;
            }
            if (!swapped) break;
        }
    }
    for (const auto &unit : std::as_const(scopeUnits)) {
        if (!edits.contains(unit)) {
            for (const auto &ref : refs.value(unit)) if (movedExternal.contains(ref)) {
                callersToBuild << unit;
                break;
            }
            continue;
        }
        const auto p = cat.units.value(unit);
        const auto unitSlots = cat.inPlaceSlots.value(unit);
        Elf input(raw.value(unit));
        bool rodataSpill = false;
        const auto pinnedVrams =
            allowOverflowArena ? fixedRamPinnedRanges.value(id) : QVector<QPair<quint32, quint32>>{};
        if (!input.fit(p, unitSlots, cat.fixed, pinnedVrams, false)) {
            if (!useOverflow) return false;
            Elf retry(raw.value(unit));
            if (retry.fit(p, unitSlots, cat.fixed, pinnedVrams, true)) {
                input = std::move(retry);
                rodataSpill = true;
            } else {
                linkUnitOverflow(out, unit, combined);
                for (auto mi = out.moved.cbegin(); mi != out.moved.cend(); ++mi)
                    combined[mi.key()] = mi.value();
                continue;
            }
        }
        Addresses base;
        QString script = assignments(out, input.refs, combined, p["bindings"].toObject()) + "SECTIONS {\n";
        for (const auto &s : std::as_const(input.sections)) {
            if (!(s.flags & 2) || !s.size) continue;
            const bool bss = s.name == ".bss";
            quint32 address = 0;
            if (bss) {
                address = number(p["bssContract"].toObject()["staticBaseNumber"]);
            } else if (rodataSpill && s.name == ".rodata") {
                overflowUsed = true;
                address = reserveOverflowCode(unit + ":.rodata", s.size, s.align, unit);
            } else {
                address = unitSlots.value(s.name).vramStart;
            }
            base[s.name] = address;
            script += s.name + " " + hex(address) + (bss ? " (NOLOAD)" : "") + " : { *(" + s.name + ") }\n";
        }
        const auto linked = linkObjects({input.bytes}, script + "}\n");
        QVector<ShiftableLinkResult::Write> unitWrites;
        bool collidesLiveText = false;
        for (auto i = base.cbegin(); i != base.cend(); ++i) {
            const auto s = linked.sections.value(i.key());
            if (s.address != *i || s.size != input.sections.value(i.key()).size)
                throw Error("In-place section offset drift in " + unit + i.key());
            if (i.key() == ".bss") continue;
            if (rodataSpill && i.key() == ".rodata") continue;
            const auto slot = unitSlots.value(i.key());
            auto block = linked.payload(i.key());
            block.resize(slot.bytes, 0);
            const auto retailSlice = retail.mid(slot.romStart, slot.bytes);
            const auto liveSlice = liveImage ? liveImage->mid(slot.romStart, slot.bytes) : retailSlice;
            // Emit minimal changed spans (word-granular in .text, byte-granular in data/rodata)
            // so untouched sibling functions and preserved entry trampolines never collide with
            // unrelated fixed hooks, and bytes already matching liveImage via Wave C overrides
            // are not redundantly rewritten.
            if (i.key() == ".text" && !(slot.romStart % 4) && !(slot.bytes % 4)) {
                auto wordUnchanged = [&](quint32 off) {
                    const auto w = u32(block, off);
                    if (w == u32(liveSlice, off)) return true;
                    if (w != u32(retailSlice, off)) return false;
                    for (quint32 b = 0; b < 4; ++b)
                        if (inSupersedable(slot.romStart + off + b))
                            return false;
                    return true;
                };
                quint32 off = 0;
                while (off < slot.bytes) {
                    if (wordUnchanged(off)) {
                        off += 4;
                        continue;
                    }
                    const quint32 runStart = off;
                    while (off < slot.bytes && !wordUnchanged(off)) {
                        for (quint32 b = 0; b < 4; ++b) {
                            const qsizetype romPos = slot.romStart + off + b;
                            if ((liveSlice.at(off + b) != retailSlice.at(off + b) || inFixedRomWrite(romPos)) &&
                                !inSupersedable(romPos))
                                collidesLiveText = true;
                        }
                        off += 4;
                    }
                    unitWrites.append({slot.romStart + runStart, block.mid(runStart, off - runStart)});
                }
            } else {
                auto byteUnchanged = [&](quint32 off) {
                    if (block.at(off) == liveSlice.at(off)) return true;
                    if (block.at(off) != retailSlice.at(off)) return false;
                    return !inSupersedable(slot.romStart + off);
                };
                quint32 off = 0;
                while (off < slot.bytes) {
                    if (byteUnchanged(off)) {
                        ++off;
                        continue;
                    }
                    const quint32 runStart = off;
                    while (off < slot.bytes && !byteUnchanged(off))
                        ++off;
                    unitWrites.append({slot.romStart + runStart, block.mid(runStart, off - runStart)});
                }
            }
        }
        if (collidesLiveText) {
            if (useOverflow) {
                linkUnitOverflow(out, unit, combined);
                for (auto mi = out.moved.cbegin(); mi != out.moved.cend(); ++mi)
                    combined[mi.key()] = mi.value();
                continue;
            }
            if (allowOverflowArena)
                return false;
        }
        if (rodataSpill) {
            const auto roSec = linked.sections.value(".rodata");
            if (roSec.size) {
                const quint32 off = roSec.address - activeOverflowRamBase;
                if (quint32(overflowCodePayload.size()) < off + roSec.size)
                    overflowCodePayload.resize(qsizetype(aligned(off + roSec.size, 16)), 0);
                overflowCodePayload.replace(qsizetype(off), roSec.size, linked.payload(".rodata"));
            }
        }
        out.writes += unitWrites;
        const int symStart = int(out.symbols.size());
        collect(out, input, linked, unit, base, rodataSpill);
        for (auto mi = out.moved.cbegin(); mi != out.moved.cend(); ++mi)
            combined[mi.key()] = mi.value();
        if (liveImage) {
            const auto retailScope = cat.retail.value(id);
            for (int si = symStart; si < out.symbols.size(); ++si) {
                auto &sym = out.symbols[si];
                if (sym.section == ".bss" || !sym.size || sym.vram < retailScope.start) continue;
                const quint32 symRom = retailScope.romStart + (sym.vram - retailScope.start);
                if (quint64(symRom) + sym.size > quint64(liveImage->size())) continue;
                QByteArray actual = liveImage->mid(qsizetype(symRom), qsizetype(sym.size));
                for (const auto &w : std::as_const(unitWrites)) {
                    const quint64 lo = std::max<quint64>(symRom, w.offset);
                    const quint64 hi = std::min<quint64>(quint64(symRom) + sym.size,
                                                         quint64(w.offset) + quint64(w.bytes.size()));
                    if (hi > lo)
                        actual.replace(qsizetype(lo - symRom), qsizetype(hi - lo),
                                       w.bytes.mid(qsizetype(lo - w.offset), qsizetype(hi - lo)));
                }
                sym.sha256 = sha256(actual);
            }
        }
    }
    prepare(callersToBuild, true);
    for (const auto &unit : callersToBuild) rebind(out, unit, movedExternal, waveC);
    out.scope.mode = "in-place";
    return true;
}

quint32 Build::reserveOverflowCode(const QString &key, quint32 size, quint32 align, const QString &unit) {
    const quint32 reqAlign = std::max(16U, align);
    if (overflowCodeAllocs.contains(key)) {
        const auto prev = overflowCodeAllocs.value(key);
        if (size <= prev.second && (prev.first % reqAlign) == 0)
            return prev.first;
    }
    const quint32 addr = aligned(overflowCodeCursor, reqAlign);
    const quint32 limit = overflowIn4mb ? overflowBssFloor : activeOverflowCodeLimit;
    if (quint64(addr) + size > limit) {
        if (overflowIn4mb)
            throw OverflowTierFull{unit, size};
        throw Error("Overflow code arena exhausted (> 1.47 MiB) while linking " + unit);
    }
    const quint32 reserved = aligned(size, 16);
    overflowCodeCursor = addr + reserved;
    overflowCodeAllocs.insert(key, {addr, reserved});
    return addr;
}

quint32 Build::reserveOverflowBss(const QString &key, quint32 size, quint32 align, const QString &unit) {
    const quint32 alignVal = std::max(16U, align);
    if (overflowBssAllocs.contains(key)) {
        const auto prev = overflowBssAllocs.value(key);
        if (size <= prev.second && (prev.first % alignVal) == 0)
            return prev.first;
    }
    quint32 addr = 0;
    const quint32 reserved = aligned(size, 16);
    if (overflowIn4mb) {
        if (reserved > overflowBssFloor - activeOverflowRamBase)
            throw OverflowTierFull{unit, reserved};
        addr = (overflowBssFloor - reserved) & ~(alignVal - 1U);
        if (addr < overflowCodeCursor)
            throw OverflowTierFull{unit, reserved};
        overflowBssFloor = addr;
    } else {
        addr = aligned(overflowBssCursor, alignVal);
        if (quint64(addr) + reserved > activeOverflowBssLimit)
            throw Error("Overflow BSS arena exhausted (> 64 KiB) while linking " + unit);
        overflowBssCursor = addr + reserved;
    }
    overflowBssAllocs.insert(key, {addr, reserved});
    return addr;
}

void Build::linkUnitOverflow(Output &out, const QString &unit, const Addresses &combined) {
    const auto p = cat.units.value(unit);
    const auto unitSlots = cat.inPlaceSlots.value(unit);
    const auto retailScope = cat.retail.value(out.scope.id);
    const auto slotsObj = p["slots"].toObject();

    // Trim KMC 16-byte section padding from .data and .bss so unmodified sizes stay at retail,
    // and pin COMMON symbols to their retail (or Wave C relocated) VRAM addresses via SHN_ABS.
    QByteArray bytes = raw.value(unit);
    {
        Elf e(bytes);
        QMap<QString, QJsonObject> commonSpecs;
        for (const auto &v : p["bssContract"].toObject()["commonSymbols"].toArray()) {
            const auto o = v.toObject();
            commonSpecs.insert(o["symbol"].toString(), o);
        }
        for (const auto &sym : std::as_const(e.symbols)) {
            if (sym.section != "COMMON") continue;
            quint32 addr = 0;
            if (commonSpecs.contains(sym.name)) {
                const auto spec = commonSpecs.value(sym.name);
                if (sym.size > number(spec["bytes"]))
                    throw Error("Overflow COMMON symbol grew beyond retail slot: " + sym.name + " in " + unit);
                addr = combined.value(sym.name, number(spec["vram"]));
            } else {
                addr = reserveOverflowBss(unit + ":COMMON:" + sym.name, sym.size, sym.value ? sym.value : 1U, unit);
            }
            put32(bytes, sym.at + 4, addr);
            put16(bytes, sym.at + 14, 0xfff1);
        }
        for (const auto *secName : {".rodata", ".data"}) {
            const QString name = QString::fromLatin1(secName);
            auto s = e.sections.value(name);
            if (!s.size) continue;
            const auto sl = slotsObj[name].toObject();
            const quint32 retailBytes = sl.isEmpty() ? 0U : number(sl["bytes"]);
            if (retailBytes > 0 && retailBytes < s.size &&
                e.payload(name).mid(retailBytes) == QByteArray(s.size - retailBytes, 0)) {
                bool safe = true;
                for (const auto &sym : std::as_const(e.symbols))
                    if (sym.section == name && (sym.value >= retailBytes || sym.value + sym.size > retailBytes))
                        safe = false;
                for (const auto &rel : std::as_const(e.relocations))
                    if (rel.section == name && rel.offset + 4 > retailBytes)
                        safe = false;
                if (safe) {
                    s.size = retailBytes;
                    put32(bytes, s.header + 20, retailBytes);
                }
            }
            const auto slot = unitSlots.value(name);
            if (slot.bytes && s.size <= slot.bytes && s.align > 1) {
                quint32 a = s.align;
                while (a > 1 && (slot.vramStart % a)) a >>= 1;
                if (a != s.align) put32(bytes, s.header + 32, a);
            }
        }
        if (auto bss = e.sections.value(".bss"); bss.size) {
            const auto contract = p["bssContract"].toObject();
            const quint32 staticBase = contract["staticBaseNumber"].isNull() ? 0U : number(contract["staticBaseNumber"]);
            const quint32 staticBytes = number(contract["staticBytes"]);
            if (staticBytes > 0 && staticBytes < bss.size) {
                bool safe = true;
                for (const auto &sym : std::as_const(e.symbols))
                    if (sym.section == ".bss" && (sym.value >= staticBytes || sym.value + sym.size > staticBytes))
                        safe = false;
                if (safe) {
                    bss.size = staticBytes;
                    put32(bytes, bss.header + 20, staticBytes);
                }
            }
            if (staticBase && bss.size <= staticBytes && bss.align > 1) {
                quint32 a = bss.align;
                while (a > 1 && (staticBase % a)) a >>= 1;
                if (a != bss.align) put32(bytes, bss.header + 32, a);
            }
        }
    }

    overflowUsed = true;
    const Elf input(bytes);
    Addresses base;
    QString script = "OUTPUT_ARCH(mips)\n" + assignments(out, input.refs, combined, p["bindings"].toObject());
    const auto aliases = p["aliases"].toObject();
    script += "SECTIONS {\n";

    const bool hasText = input.sections.value(".text").size != 0;
    const bool hasRodata = input.sections.value(".rodata").size != 0;
    const bool hasData = input.sections.value(".data").size != 0;
    const bool hasBss = input.sections.value(".bss").size != 0;

    if (hasText) {
        const auto s = input.sections.value(".text");
        const quint32 addr = reserveOverflowCode(unit + ":.text", s.size, s.align, unit);
        base[".text"] = addr;
        script += ".text " + hex(addr) + " : { *(.text) }\n";
    }
    bool rodataInOverflow = false;
    if (hasRodata) {
        const auto s = input.sections.value(".rodata");
        const auto slot = unitSlots.value(".rodata");
        if (slot.bytes && s.size <= slot.bytes) {
            base[".rodata"] = slot.vramStart;
            script += ".rodata " + hex(slot.vramStart) + " : { *(.rodata) }\n";
        } else {
            const quint32 addr = reserveOverflowCode(unit + ":.rodata", s.size, s.align, unit);
            base[".rodata"] = addr;
            rodataInOverflow = true;
            script += ".rodata " + hex(addr) + " : { *(.rodata) }\n";
        }
    }
    bool dataInOverflow = false;
    if (hasData) {
        const auto s = input.sections.value(".data");
        const auto slot = unitSlots.value(".data");
        if (slot.bytes && s.size <= slot.bytes) {
            base[".data"] = slot.vramStart;
            script += ".data " + hex(slot.vramStart) + " : { *(.data) }\n";
        } else {
            // Ensure no externally referenced global .data symbol would move.
            for (const auto &sym : std::as_const(input.symbols)) {
                if (!sym.binding || sym.section != ".data") continue;
                if (cat.fixed.contains(sym.name))
                    throw Error("Overflow .data cannot move early-boot symbol " + sym.name + " in " + unit);
                for (const auto &c : callers.value(sym.name))
                    if (c != unit)
                        throw Error("Overflow .data cannot move externally referenced symbol " + sym.name + " in " + unit);
            }
            const quint32 addr = reserveOverflowCode(unit + ":.data", s.size, s.align, unit);
            base[".data"] = addr;
            dataInOverflow = true;
            script += ".data " + hex(addr) + " : { *(.data) }\n";
        }
    }
    if (hasBss) {
        const auto s = input.sections.value(".bss");
        const auto contract = p["bssContract"].toObject();
        const quint32 staticBase = contract["staticBaseNumber"].isNull() ? 0U : number(contract["staticBaseNumber"]);
        const quint32 staticBytes = number(contract["staticBytes"]);
        if (staticBase && s.size <= staticBytes) {
            base[".bss"] = staticBase;
            script += ".bss " + hex(staticBase) + " (NOLOAD) : { *(.bss) }\n";
        } else {
            for (const auto &sym : std::as_const(input.symbols)) {
                if (!sym.binding || (sym.section != ".bss" && sym.section != "COMMON")) continue;
                if (cat.fixed.contains(sym.name))
                    throw Error("Overflow .bss cannot move early-boot symbol " + sym.name + " in " + unit);
                for (const auto &c : callers.value(sym.name))
                    if (c != unit)
                        throw Error("Overflow .bss cannot move externally referenced symbol " + sym.name + " in " + unit);
            }
            const quint32 addr = reserveOverflowBss(unit + ":.bss", s.size, s.align, unit);
            base[".bss"] = addr;
            script += ".bss " + hex(addr) + " (NOLOAD) : { *(.bss) }\n";
        }
    }
    script += "}\n";
    for (auto i = aliases.begin(); i != aliases.end(); ++i) {
        const auto a = i->toObject();
        const auto target = a["symbol"].toString();
        if (input.defined.contains(target) && input.refs.contains(i.key()))
            script += i.key() + " = " + target + " + " + hex(number(a["offset"])) + ";\n";
    }

    const auto linked = linkObjects({input.bytes}, script);
    for (auto i = base.cbegin(); i != base.cend(); ++i) {
        const auto s = linked.sections.value(i.key());
        if (s.address != *i || s.size != input.sections.value(i.key()).size)
            throw Error("Overflow section offset drift in " + unit + " " + i.key());
    }

    auto writeOverflowPayload = [&](const QString &secName) {
        const auto s = linked.sections.value(secName);
        if (!s.size) return;
        const quint32 off = s.address - activeOverflowRamBase;
        if (quint32(overflowCodePayload.size()) < off + s.size)
            overflowCodePayload.resize(qsizetype(aligned(off + s.size, 16)), 0);
        overflowCodePayload.replace(qsizetype(off), s.size, linked.payload(secName));
    };

    if (hasText) writeOverflowPayload(".text");
    if (hasRodata && rodataInOverflow) writeOverflowPayload(".rodata");
    if (hasData && dataInOverflow) writeOverflowPayload(".data");

    auto inSupersedablePos = [&](qsizetype pos) {
        for (const auto &r : std::as_const(supersedableRanges))
            if (pos >= r.begin && pos < r.end) return true;
        return false;
    };
    auto emitRetailDiff = [&](const QString &secName) {
        const auto slot = unitSlots.value(secName);
        auto block = linked.payload(secName);
        block.resize(slot.bytes, 0);
        const auto retailSlice = retail.mid(slot.romStart, slot.bytes);
        const auto liveSlice = liveImage ? liveImage->mid(slot.romStart, slot.bytes) : retailSlice;
        auto byteUnchanged = [&](quint32 off) {
            if (block.at(off) == liveSlice.at(off)) return true;
            if (block.at(off) != retailSlice.at(off)) return false;
            return !inSupersedablePos(slot.romStart + off);
        };
        quint32 off = 0;
        while (off < slot.bytes) {
            if (byteUnchanged(off)) {
                ++off;
                continue;
            }
            const quint32 runStart = off;
            while (off < slot.bytes && !byteUnchanged(off))
                ++off;
            out.writes.append({slot.romStart + runStart, block.mid(runStart, off - runStart)});
        }
    };

    // Emit minimal changed-span writes for retail-placed .rodata and .data.
    if (hasRodata && !rodataInOverflow) emitRetailDiff(".rodata");
    if (hasData && !dataInOverflow) emitRetailDiff(".data");

    // Mirror any changed global .rodata symbol bytes back into retail ROM when .rodata spilled to overflow,
    // and export brand-new non-retail global .rodata tables so co-resident scopes can bind them.
    if (hasRodata && rodataInOverflow) {
        const auto roSec = linked.sections.value(".rodata");
        const auto roPay = linked.payload(".rodata");
        for (const auto &sym : std::as_const(input.symbols)) {
            if (!sym.binding || sym.section != ".rodata" || !sym.size) continue;
            const quint32 rv = cat.fallback.value(sym.name);
            if (!rv) {
                const quint32 ovfVram = base.value(".rodata") + sym.value;
                out.moved[sym.name] = ovfVram;
                out.overflowSymbols.append({"overflow:arena", unit, sym.name, "GLOBAL", ".rodata", "r",
                                            0U, ovfVram, 0, sym.size,
                                            sha256(roPay.mid(sym.value, sym.size))});
                continue;
            }
            if (rv < retailScope.dataStart || quint64(rv) + sym.size > retailScope.dataEnd) continue;
            const quint32 retailRom = retailScope.romStart + (rv - retailScope.start);
            const auto symBytes = roPay.mid(sym.value, sym.size);
            if (symBytes != retail.mid(retailRom, sym.size) &&
                (!liveImage || symBytes != liveImage->mid(retailRom, sym.size)))
                out.writes.append({retailRom, symBytes});
        }
    }

    // Emit 8-byte MIPS trampolines (j overflowVram; nop) at every global function entry in retail ROM,
    // skipping any untouched sibling function already patched by a non-supersedable Wave C feature.
    auto inSupersedable = [&](qsizetype pos) {
        for (const auto &r : std::as_const(supersedableRanges))
            if (pos >= r.begin && pos < r.end) return true;
        return false;
    };
    auto inFixedRomWrite = [&](qsizetype pos) {
        for (const auto &r : std::as_const(fixedRomWriteRanges))
            if (pos >= r.begin && pos < r.end) return true;
        return false;
    };
    const auto textPay = hasText ? linked.payload(".text") : QByteArray{};
    for (const auto &sym : std::as_const(input.symbols)) {
        if (!sym.binding) {
            if (sym.section == ".text" && sym.size && !sym.name.isEmpty() && sym.type == 2) {
                const quint32 ovfVram = base.value(".text") + sym.value;
                out.overflowSymbols.append({"overflow:arena", unit, sym.name, "LOCAL", ".text", "rx",
                                            cat.fallback.value(sym.name), ovfVram, 0, sym.size,
                                            sha256(textPay.mid(sym.value, sym.size))});
            }
            continue;
        }
        if (sym.section != ".text" || !sym.size) continue;
        const quint32 ovfVram = base.value(".text") + sym.value;
        const quint32 retailVram = cat.fallback.value(sym.name);
        if (!retailVram) {
            // New global helper function added by a patch/fix: lives purely in overflow arena.
            out.moved[sym.name] = ovfVram;
            out.overflowSymbols.append({"overflow:arena", unit, sym.name, "GLOBAL", ".text", "rx",
                                        0U, ovfVram, 0, sym.size,
                                        sha256(textPay.mid(sym.value, sym.size))});
            continue;
        }
        if (retailVram < retailScope.textStart || quint64(retailVram) + 8 > retailScope.textEnd)
            throw Error("Missing retail .text entry for overflowed function " + sym.name + " in " + unit);
        const quint32 retailRom = retailScope.romStart + (retailVram - retailScope.start);
        bool waveCOwned = false;
        if (liveImage) {
            const quint32 checkLen = std::min<quint32>(sym.size, retailScope.textEnd - retailVram);
            for (quint32 b = 0; b < checkLen; ++b) {
                const qsizetype romPos = retailRom + b;
                if ((liveImage->at(romPos) != retail.at(romPos) || inFixedRomWrite(romPos)) &&
                    !inSupersedable(romPos)) {
                    waveCOwned = true;
                    break;
                }
            }
        }
        if (waveCOwned) continue;
        // Keep untouched sibling functions whose linked machine code is bit-for-bit identical
        // to retail in place so early-boot siblings (e.g., func_0003fca4 before lc_boot_overflow)
        // stay resident in retail ROM without jumping into uninitialized overflow RAM.
        if (sym.size <= retailScope.textEnd - retailVram &&
            textPay.mid(sym.value, sym.size) == retail.mid(retailRom, sym.size))
            continue;

        const quint32 jumpWord = 0x08000000U | ((ovfVram >> 2) & 0x03FFFFFFU);
        QByteArray tramp(8, 0);
        put32(tramp, 0, jumpWord);
        put32(tramp, 4, 0U);
        out.writes.append({retailRom, tramp});
        out.words[retailVram] = jumpWord;
        out.words[retailVram + 4] = 0U;

        out.overflowSymbols.append({"overflow:arena", unit, sym.name, "GLOBAL", ".text", "rx",
                                    retailVram, ovfVram, 0, sym.size,
                                    sha256(textPay.mid(sym.value, sym.size))});
    }
}

void Build::linkModScope(Output &out, const Addresses &external) {
    auto &s = out.scope;
    auto units = cat.byScope.value(s.id);
    prepare(units, false);
    QSet<QString> defined, undefined;
    QVector<Elf> inputs;
    QVector<QByteArray> objects;
    auto compactForFullLink = [&](QByteArray bytes, const QString &unit) {
        Elf e(bytes);
        const bool edited = edits.contains(unit);
        const auto slotsObj = cat.units.value(unit)["slots"].toObject();
        // KMC pads every object's .text to 16 bytes with trailing zeros even though MIPS
        // instructions only need 4-byte alignment. Trim only provably unused trailing zero
        // padding past all symbols and relocations so full-relink preserves retail headroom.
        if (const auto s = e.sections.value(".text"); s.size) {
            quint32 used = 0;
            for (const auto &sym : std::as_const(e.symbols)) {
                if (sym.section != ".text") continue;
                used = std::max(used, sym.value + (sym.size ? sym.size : 4U));
            }
            for (const auto &rel : std::as_const(e.relocations))
                if (rel.section == ".text") used = std::max(used, rel.offset + 4U);
            used = aligned(used, 4);
            if (used > 0 && used < s.size && e.payload(".text").mid(used) == QByteArray(s.size - used, 0))
                put32(bytes, s.header + 20, used);
            if (s.align > 4)
                put32(bytes, s.header + 32, 4);
        }
        const bool hasAux = cat.units.value(unit)["hasAuxiliaries"].toBool();
        for (const auto *secName : {".rodata", ".data"}) {
            const QString name = QString::fromLatin1(secName);
            const auto s = e.sections.value(name);
            if (!s.size) continue;
            const auto sl = slotsObj[name].toObject();
            if (!edited && (!hasAux || name == ".data") && !sl.isEmpty()) {
                const quint32 retailBytes = number(sl["bytes"]);
                const quint32 retailAlign = std::max(1U, number(sl["align"]));
                if (retailBytes > 0 && retailBytes < s.size &&
                    e.payload(name).mid(retailBytes) == QByteArray(s.size - retailBytes, 0)) {
                    bool safe = true;
                    for (const auto &sym : std::as_const(e.symbols))
                        if (sym.section == name && (sym.value >= retailBytes || sym.value + sym.size > retailBytes))
                            safe = false;
                    for (const auto &rel : std::as_const(e.relocations))
                        if (rel.section == name && rel.offset + 4 > retailBytes)
                            safe = false;
                    if (safe) put32(bytes, s.header + 20, retailBytes);
                }
                if (s.align > retailAlign)
                    put32(bytes, s.header + 32, retailAlign);
            } else if (hasAux && name == ".rodata") {
                const quint32 targetAlign = std::min(s.align, 8U);
                if (s.align > targetAlign)
                    put32(bytes, s.header + 32, targetAlign);
                if (!edited) {
                    quint32 partSum = 0;
                    for (const auto &pv : cat.units.value(unit)["projectedCaller"].toObject()["parts"].toArray()) {
                        const auto pt = pv.toObject();
                        const auto ps = pt["section"].toString();
                        if (ps == ".rodata" || ps.endsWith(".rodata") || ps.contains(".ro"))
                            partSum += number(pt["size"]);
                    }
                    quint32 used = partSum;
                    for (const auto &sym : std::as_const(e.symbols))
                        if (sym.section == name) used = std::max(used, sym.value + (sym.size ? sym.size : 4U));
                    for (const auto &rel : std::as_const(e.relocations))
                        if (rel.section == name) used = std::max(used, rel.offset + 4U);
                    used = aligned(used, targetAlign);
                    if (used > 0 && used < s.size && e.payload(name).mid(used) == QByteArray(s.size - used, 0))
                        put32(bytes, s.header + 20, used);
                }
            } else {
                const quint32 retailAlign = sl.isEmpty() ? 8U : std::max(1U, number(sl["align"]));
                const quint32 targetAlign = std::min(s.align, std::max(8U, retailAlign));
                if (s.align > targetAlign)
                    put32(bytes, s.header + 32, targetAlign);
            }
        }
        if (const auto bss = e.sections.value(".bss"); bss.size && !edited) {
            const auto contract = cat.units.value(unit)["bssContract"].toObject();
            const quint32 staticBytes = number(contract["staticBytes"]);
            const quint32 staticBase = contract["staticBaseNumber"].isNull() ? 0U : number(contract["staticBaseNumber"]);
            const quint32 maxAlign = staticBytes < 2 ? 1U : staticBytes < 4 ? 2U : staticBytes < 8 ? 4U : 8U;
            const quint32 targetAlign = staticBase ? std::max(1U, std::min(maxAlign, staticBase & (0U - staticBase))) : maxAlign;
            if (staticBytes > 0 && staticBytes < bss.size) {
                bool safe = true;
                for (const auto &sym : std::as_const(e.symbols))
                    if (sym.section == ".bss" && (sym.value >= staticBytes || sym.value + sym.size > staticBytes))
                        safe = false;
                if (safe) put32(bytes, bss.header + 20, staticBytes);
            }
            if (bss.align > targetAlign)
                put32(bytes, bss.header + 32, targetAlign);
        }
        return bytes;
    };
    auto append = [&](const QByteArray &bytes) {
        const Elf input(bytes);
        if (defined.intersects(input.defined)) throw Error("Duplicate global definition in " + s.id);
        defined.unite(input.defined);
        undefined.unite(input.refs);
        inputs.append(input);
        objects.append(input.bytes);
    };
    for (const auto &unit : std::as_const(units)) append(compactForFullLink(raw.value(unit), unit));
    const auto storage = retained(s.id, defined);
    if (!storage.isEmpty()) {
        append(storage);
        units << "retained:" + s.id;
    }
    undefined.subtract(defined);
    QString script = "OUTPUT_ARCH(mips)\nSECTIONS {\n.text " + hex(s.start) + " : { *(.text) }\n"
        ". = ALIGN(16);\n.rodata : { *(.rodata) }\n. = ALIGN(16);\n.data : { *(.data) }\n"
        ". = ALIGN(16);\n.bss (NOLOAD) : { *(.bss) *(.sbss) *(.scommon) *(COMMON) }\n}\n";
    for (const auto &unit : std::as_const(units)) {
        const auto aliases = cat.units.value(unit)["aliases"].toObject();
        for (auto i = aliases.begin(); i != aliases.end(); ++i) {
            const auto a = i->toObject();
            const auto target = a["symbol"].toString();
            if (defined.contains(target) && undefined.remove(i.key()))
                script += i.key() + " = " + target + " + " + hex(number(a["offset"])) + ";\n";
        }
    }
    const auto linked = linkObjects(objects, script + assignments(out, undefined, external));
    s.mode = "full-relink";
    s.textStart = s.start;
    quint32 cursor = s.start;
    QVector<Addresses> bases(inputs.size());
    for (const QString &name : {QString(".text"), QString(".rodata"), QString(".data"), QString(".bss")}) {
        const auto section = linked.sections.value(name);
        if (section.size && (section.address != aligned(cursor, std::max(16U,section.align)) ||
                             quint64(section.address) + section.size > 0x80400000ULL))
            throw Error("Unexpected full-link section address in " + s.id + name);
        quint32 address = section.address;
        for (int i = 0; i < inputs.size(); ++i) {
            const auto part = inputs.at(i).sections.value(name);
            if (!part.size) continue;
            address = aligned(address, part.align);
            bases[i][name] = address;
            address += part.size;
        }
        if (address > section.address + section.size) throw Error("Incomplete linked section " + name);
        if (section.size) cursor = aligned(section.address + section.size);
        if (name == ".text") s.textEnd = s.dataStart = cursor;
        if (name == ".data") s.dataEnd = s.bssStart = cursor;
    }
    s.bssEnd = cursor;
    s.reservationEnd = std::max(s.reservationEnd, s.bssEnd);
    out.payload = QByteArray(s.bssStart - s.start, 0);
    for (const auto &name : {".text", ".rodata", ".data"}) {
        const auto section = linked.sections.value(name);
        if (section.size) out.payload.replace(section.address - s.start, section.size, linked.payload(name));
    }
    for (int i = 0; i < inputs.size(); ++i) collect(out, inputs.at(i), linked, units.at(i), bases.at(i));
    const auto boundaries = cat.metadata.value(s.id)["boundaries"].toObject();
    for (auto i = boundaries.begin(); i != boundaries.end(); ++i) {
        const auto kind = i->toObject()["kind"].toString();
        const auto value = kind.endsWith("text_start") ? s.start : kind.endsWith("data_start") ? s.dataStart :
                           kind.endsWith("bss_start") ? s.bssStart : s.bssEnd;
        if (value != cat.fallback.value(i.key())) out.moved[i.key()] = value;
    }
}
} // namespace lordly::shift
