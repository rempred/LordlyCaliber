#include "rebuild/shiftable_internal.h"
#include "rebuild/shiftable_inprocess_linker.h"
#include "rebuild/elf_linker.h"
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QMutex>
#include <QMutexLocker>
#include <QRunnable>
#include <QThreadPool>
#include <QWaitCondition>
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
bool byteInRangeList(qsizetype offset, const QVector<ExportRange> &ranges) {
    for (const auto &r : ranges)
        if (offset >= r.begin && offset < r.end)
            return true;
    return false;
}
QString resolveProjectedRodataSection(const QString &script) {
    const int idx = script.indexOf(QStringLiteral("*(.rodata)"));
    if (idx < 0) return {};
    const int lineStart = script.lastIndexOf('\n', idx) + 1;
    const QString line = script.mid(lineStart, idx - lineStart).trimmed();
    const int sep = line.indexOf(' ');
    return sep > 0 ? line.left(sep) : QString{};
}
// True iff any .text R_MIPS_LO16 relocation targets secName from a 64-bit MIPS
// load/store (ldc1/sdc1/ld/sd) that hardware-requires 8-byte alignment. KMC GCC
// frequently emits sh_addralign=16 on ordinary .data/.bss/.rodata slots whose
// retail placement is 4 mod 8 without any 64-bit accesses; gating 8-byte
// enforcement on actual 64-bit relocations keeps those slots in-place cleanly.
bool sectionNeeds8ByteAlign(const Elf &e, const QString &secName) {
    if (!e.sections.contains(secName)) return false;
    // KMC GCC only gives .rodata sh_addralign >= 8 when it actually holds a 64-bit
    // constant (double/f64/u64), which may be loaded via ldc1 by another TU in the scope.
    if (secName == ".rodata" && e.sections.value(secName).align >= 8U)
        return true;
    QSet<QString> secSyms;
    for (const auto &sym : std::as_const(e.symbols))
        if (sym.section == secName && !sym.name.isEmpty())
            secSyms.insert(sym.name);
    for (const auto &rel : std::as_const(e.relocations)) {
        if (rel.type != 6U) continue; // R_MIPS_LO16
        if (rel.section != ".text" && !rel.section.startsWith(".text.")) continue;
        if (rel.target != secName && !secSyms.contains(rel.symbol)) continue;
        const auto tsec = e.sections.value(rel.section);
        if (!tsec.size || rel.offset + 4U > tsec.size) continue;
        const quint32 w = u32(e.bytes, tsec.offset + rel.offset);
        const quint32 op = w >> 26;
        if (op == 0x35U || op == 0x3DU || op == 0x37U || op == 0x3FU)
            return true;
    }
    return false;
}
}

QByteArray Build::composeInPlaceSymbolDigest(
    const LinkedScope &retailScope, const LinkedSymbol &sym, const QByteArray &linkedBytes,
    const QVector<ShiftableLinkResult::Write> &unitWrites, bool isProjectedCaller,
    const QVector<ExportRange> &activeRelocRanges,
    const QVector<ExportRange> &preservedRelocRanges) const {
    if (sym.section == ".bss")
        return {};
    if (linkedBytes.size() != qsizetype(sym.size))
        throw Error("Linked symbol byte length mismatch for " + sym.name);
    if (!sym.size)
        return sha256(QByteArray{});
    if (sym.vram < retailScope.start)
        throw Error("In-place symbol below scope base: " + sym.name);
    const quint32 symRom = retailScope.romStart + (sym.vram - retailScope.start);
    if (!liveImage) {
        for (const auto &w : unitWrites) {
            const quint64 lo = std::max<quint64>(symRom, w.offset);
            const quint64 hi = std::min<quint64>(quint64(symRom) + sym.size,
                                                 quint64(w.offset) + quint64(w.bytes.size()));
            if (hi > lo && linkedBytes.mid(qsizetype(lo - symRom), qsizetype(hi - lo)) !=
                               w.bytes.mid(qsizetype(lo - w.offset), qsizetype(hi - lo)))
                throw Error("In-place write diverges from linked bytes for " + sym.name);
        }
        return sha256(linkedBytes);
    }
    if (quint64(symRom) + sym.size > quint64(liveImage->size()) ||
        quint64(symRom) + sym.size > quint64(retail.size()))
        throw Error("In-place symbol extends past ROM bounds: " + sym.name);
    QByteArray composed = liveImage->mid(qsizetype(symRom), qsizetype(sym.size));
    QByteArray written(qsizetype(sym.size), 0);
    for (const auto &w : unitWrites) {
        const quint64 lo = std::max<quint64>(symRom, w.offset);
        const quint64 hi = std::min<quint64>(quint64(symRom) + sym.size,
                                             quint64(w.offset) + quint64(w.bytes.size()));
        if (hi <= lo) continue;
        const qsizetype dst = qsizetype(lo - symRom);
        const qsizetype src = qsizetype(lo - w.offset);
        const qsizetype len = qsizetype(hi - lo);
        for (qsizetype b = 0; b < len; ++b) {
            if (written.at(dst + b))
                throw Error("Overlapping in-place writes inside " + sym.name + " at " +
                            hex(quint32(lo + quint64(b))));
            const char byte = w.bytes.at(src + b);
            if (byte != linkedBytes.at(dst + b))
                throw Error("In-place write diverges from linked bytes for " + sym.name + " at " +
                            hex(quint32(lo + quint64(b))));
            composed[dst + b] = byte;
            written[dst + b] = 1;
        }
    }
    for (quint32 b = 0; b < sym.size; ++b) {
        if (written.at(qsizetype(b))) continue;
        const char linkedByte = linkedBytes.at(qsizetype(b));
        if (composed.at(qsizetype(b)) == linkedByte) continue;
        const qsizetype pos = qsizetype(symRom) + qsizetype(b);
        const bool ok = isProjectedCaller
            ? (byteInRangeList(pos, activeRelocRanges)
                   ? byteInRangeList(pos, preservedRelocRanges)
                   : (linkedByte == retail.at(pos)))
            : (linkedByte == retail.at(pos) && !isSupersedableByte(pos));
        if (!ok)
            throw Error("Dropped in-place write inside " + sym.name + " at " + hex(quint32(pos)));
    }
    return sha256(composed);
}

QByteArray Build::compile(const QString &unit, bool caller, QByteArray *splitOut) const {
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
    QJsonObject recipe{{"mode",caller ? "projected-v1" : "raw-split-v1"},{"profile",p["compilerProfile"]},
        {"fingerprint",QString::fromLatin1(cat.fingerprint)},{"headers",p["headers"]},
        {"cc1",plan["cc1"]},{"assembler",plan["assemble"]},{"cpp","-P -undef -nostdinc mips3 big-endian v1"},
        {"projection",caller ? plan["objectSha256"] : QJsonValue()}};
    if (!overrideDigests.isEmpty()) recipe["headerOverrides"] = overrideDigests;
    const auto key = compiler.cache_.key(source, QJsonDocument(recipe).toJson(QJsonDocument::Compact));
    QByteArray object, splitObject;
    if (caller) {
        object = compiler.cache_.load(key, {"object"}).value("object");
    } else {
        const auto cached = compiler.cache_.load(key, {"object", "splitObject"});
        object = cached.value("object");
        splitObject = cached.value("splitObject");
    }
    const bool miss = object.isEmpty() || (!caller && splitObject.isEmpty());
    if (miss) {
        const QString dirPath = nextWorkSubdir();
        QDir dir(dirPath);
        for (auto i = headers.cbegin(); i != headers.cend(); ++i) {
            const auto file = dir.filePath(i.key());
            if (!QDir().mkpath(QFileInfo(file).absolutePath())) throw Error("Cannot stage header " + i.key());
            writeTempFile(file, *i);
        }
        writeTempFile(dir.filePath("source.c"), source);
        if (caller) {
            object = compiler.buildProducerObject(dirPath, plan, true);
        } else {
            QByteArray rawSplit;
            compiler.buildProducerObjects(dirPath, plan, false, &rawSplit);
            object = strip(dirPath, QStringLiteral("source.o"), QStringLiteral("clean.o"));
            splitObject = strip(dirPath, QStringLiteral("split.o"), QStringLiteral("clean_split.o"));
        }
    }
    if (caller && sha256(object) != plan["objectSha256"].toString().toLower().toLatin1())
        throw Error("Unauthenticated projected caller " + unit);
    const Elf checked(object, false, caller);
    if (!caller) {
        const Elf checkedSplit(splitObject, false, false, true);
        if (checkedSplit.sections.value(".text").size != 0)
            throw Error("Unpartitioned .text bytes in split unit " + unit);
    }
    if (miss) {
        if (caller)
            compiler.cache_.store(key, {{"object", object}});
        else
            compiler.cache_.store(key, {{"object", object}, {"splitObject", splitObject}});
    }
    if (!caller && splitOut)
        *splitOut = splitObject;
    return object;
}

void Build::prepare(const QStringList &units, bool caller) {
    auto &objects = caller ? projected : raw;
    struct Job { QString unit; QByteArray bytes; QByteArray splitBytes; std::exception_ptr error; };
    std::vector<Job> jobs;
    QSet<QString> seen;
    for (const auto &unit : units) {
        if (seen.contains(unit)) continue;
        if (!objects.contains(unit) || (!caller && !splitRaw.contains(unit))) {
            seen.insert(unit);
            jobs.push_back({unit, {}, {}, {}});
        }
    }
    if (jobs.empty()) return;
    const int total = int(jobs.size());
    if (progress)
        progress(QString("Compiling %1 shiftable C unit(s)").arg(total), 0, total);

    QMutex doneMtx;
    QWaitCondition doneCond;
    int doneCount = 0;

    for (int i = 0; i < total; ++i) {
        Job *job = &jobs[size_t(i)];
        pool_.start([this, job, caller, &doneMtx, &doneCond, &doneCount]() {
            try {
                job->bytes = compile(job->unit, caller, caller ? nullptr : &job->splitBytes);
            } catch (...) {
                job->error = std::current_exception();
            }
            QMutexLocker lock(&doneMtx);
            ++doneCount;
            doneCond.wakeOne();
        });
    }

    int lastReported = 0;
    while (true) {
        int currentDone = 0;
        {
            QMutexLocker lock(&doneMtx);
            while (doneCount == lastReported && doneCount < total)
                doneCond.wait(&doneMtx);
            currentDone = doneCount;
        }
        if (progress && currentDone > lastReported)
            progress(QString("Compiled %1 of %2 shiftable C unit(s)").arg(currentDone).arg(total), currentDone, total);
        lastReported = currentDone;
        if (currentDone >= total)
            break;
    }
    pool_.waitForDone();

    for (const auto &job : jobs) {
        if (job.error) std::rethrow_exception(job.error);
        objects.insert(job.unit, job.bytes);
        if (!caller) splitRaw.insert(job.unit, job.splitBytes);
        producerHashes[job.unit] = edits.contains(job.unit) ? sha256(edits.value(job.unit)) :
            cat.units.value(job.unit)["sourceSha256"].toString().toLower().toLatin1();
    }
}

Elf Build::linkObjects(const QVector<QByteArray> &objects, const QString &script) const {
    QCryptographicHash keyHash(QCryptographicHash::Sha256);
    const quint32 count = quint32(objects.size());
    keyHash.addData(QByteArrayView(reinterpret_cast<const char *>(&count), sizeof(count)));
    for (const auto &bytes : objects) {
        const quint64 sz = quint64(bytes.size());
        keyHash.addData(QByteArrayView(reinterpret_cast<const char *>(&sz), sizeof(sz)));
        keyHash.addData(bytes);
    }
    const QByteArray scriptUtf8 = script.toUtf8();
    const quint64 ssz = quint64(scriptUtf8.size());
    keyHash.addData(QByteArrayView(reinterpret_cast<const char *>(&ssz), sizeof(ssz)));
    keyHash.addData(scriptUtf8);
    const QByteArray cacheKey = keyHash.result();

    {
        QMutexLocker lock(&linkCacheMutex_);
        auto it = linkCache_.constFind(cacheKey);
        if (it != linkCache_.cend())
            return it.value();
    }

    auto runGnuLd = [&]() -> Elf {
        const QString dirPath = nextWorkSubdir();
        QDir dir(dirPath);
        QStringList args{"-EB","-m","elf32bmip","-T","scope.ld","-o","scope.elf"};
        int index = 0;
        for (const auto &bytes : objects) {
            const auto path = "u" + QString::number(index++) + ".o";
            writeTempFile(dir.filePath(path), bytes);
            args << path;
        }
        writeTempFile(dir.filePath("scope.ld"), scriptUtf8);
        compiler.run("mips-kmc-elf-ld.exe", args, dirPath);
        return Elf(readBuildFile(dir.filePath("scope.elf")), true, true);
    };

    const bool disableInProc = qEnvironmentVariableIntValue("LORDLY_DISABLE_INPROCESS_LINKER") != 0;
    const bool verifyParity = qEnvironmentVariableIntValue("LORDLY_VERIFY_INPROCESS_LINKER") != 0;

    std::optional<Elf> result;
    if (!disableInProc) {
        result = tryLinkObjectsInProcess(objects, script);
        if (result.has_value() && verifyParity) {
            const Elf refLd = runGnuLd();
            verifyInProcessLinkParity(*result, refLd,
                                      QString("%1 object(s)").arg(objects.size()));
        }
    }
    if (!result.has_value())
        result = runGnuLd();

    {
        QMutexLocker lock(&linkCacheMutex_);
        linkCache_.insert(cacheKey, *result);
    }
    return *result;
}

QString Build::assignmentsOnly(Addresses &importsOut, const QSet<QString> &undefined,
                               const Addresses &external, const QJsonObject &bindings) const {
    QString script;
    for (const auto &name : ordered(undefined)) {
        const auto value = external.value(name, bindings.contains(name) ? number(bindings[name]) : cat.fallback.value(name));
        if (!value && !cat.fallback.contains(name) && !external.contains(name))
            throw Error("Unresolved MIPS symbol " + name);
        script += name + " = " + hex(value) + ";\n";
        importsOut[name] = value;
    }
    return script;
}

QString Build::assignments(Output &out, const QSet<QString> &undefined, const Addresses &external,
                           const QJsonObject &bindings) const {
    return assignmentsOnly(out.imports, undefined, external, bindings);
}

void Build::collect(Output &out, const Elf &input, const Elf &linked, const QString &unit, const Addresses &base,
                    bool rodataInOverflow) {
    Addresses exports;
    for (const auto &s : linked.symbols) if (s.binding) exports.insert(s.name, s.value);
    const auto producer = cat.units.value(unit);
    const auto aliases = producer["aliases"].toObject();
    const bool hasAux = producer["hasAuxiliaries"].toBool();
    quint32 minAuxRodataOff = 0xffffffffU;
    if (hasAux) {
        for (const auto &v : producer["symbols"].toArray()) {
            const auto sym = v.toObject();
            if (sym["section"].toString() == ".rodata")
                minAuxRodataOff = std::min(minAuxRodataOff, number(sym["offset"]));
        }
        if (minAuxRodataOff == 0xffffffffU) minAuxRodataOff = 0U;
    }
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
            const quint32 auxShift = (hasAux && s.section == ".rodata") ? minAuxRodataOff : 0U;
            for (const auto &v : producer["symbols"].toArray()) {
                const auto sym = v.toObject();
                if (hasStart && sym["name"] == s.name && sym["section"] == s.section) {
                    const quint32 off = number(sym["offset"]);
                    original = baseStart + (off >= auxShift ? (off - auxShift) : off);
                }
            }
            publish(s.name, s.section, address, s.size, "LOCAL", original);
            continue;
        }
        if (s.name.startsWith("__lc_retail_")) continue;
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
Build::RebindUnitResult Build::computeRebind(const QString &scopeId, const QString &unit,
                                             const Addresses &movedExternal,
                                             const Addresses &waveCExternal) const {
    RebindUnitResult res;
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
    const auto linked = linkObjects(
        {bytes}, assignmentsOnly(res.imports, input.refs, combined, p["bindings"].toObject()) + script.mid(split));
    const auto addresses = plan["sections"].toObject();
    const QString mixedRodataSection =
        addresses.contains(".rodata") ? QStringLiteral(".rodata") : resolveProjectedRodataSection(script);
    struct PermittedReloc {
        bool isMoved = false;
        QString symbol;
    };
    QMap<QString, QMap<quint32, PermittedReloc>> permitted;
    for (const auto &r : input.relocations) {
        if (!r.target.isEmpty() || !combined.contains(r.symbol)) continue;
        QString name = r.section;
        if (name == plan["text"].toString()) name = ".text";
        else if (name.endsWith(".data")) name = ".data";
        else if (name.endsWith(".rodata")) name = mixedRodataSection.isEmpty() ? QStringLiteral(".rodata") : mixedRodataSection;
        const bool isMoved = movedExternal.contains(r.symbol);
        auto &slot = permitted[name][r.offset];
        if (!slot.isMoved && isMoved) {
            slot.isMoved = true;
            slot.symbol = r.symbol;
        } else if (slot.symbol.isEmpty()) {
            slot.symbol = r.symbol;
        }
    }
    const auto retailScope = cat.retail.value(scopeId);
    QVector<ExportRange> protectedWaveCFunctions;
    if (liveImage) {
        for (const auto &sym : linked.symbols) {
            if (!sym.binding || sym.size < 8 || !input.defined.contains(sym.name) || sym.section != ".text")
                continue;
            if (sym.value < retailScope.start || sym.value >= retailScope.dataEnd)
                continue;
            const quint32 fnRom = retailScope.romStart + (sym.value - retailScope.start);
            if (quint64(fnRom) + sym.size <= quint64(liveImage->size()) &&
                quint64(fnRom) + sym.size <= quint64(retail.size()) &&
                hasLiveModifiedRange(qsizetype(fnRom), sym.size)) {
                protectedWaveCFunctions.append({qsizetype(fnRom), qsizetype(fnRom + sym.size)});
            }
        }
    }
    QVector<ShiftableLinkResult::Write> unitWrites;
    QVector<ExportRange> activeRelocRanges;
    QVector<ExportRange> preservedRelocRanges;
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
                const auto entry = permitted[name].take(offset + i);
                const auto word = u32(block, i);
                const quint32 romAt = pos + i;
                activeRelocRanges.append({qsizetype(romAt), qsizetype(romAt) + 4});
                if (entry.isMoved) {
                    const quint32 current = liveImage ? u32(*liveImage, romAt) : u32(retail, romAt);
                    if (word != current) {
                        if (isProtectedLiveRange(qsizetype(romAt), 4)) {
                            if (isUserPatchRange(qsizetype(romAt), 4)) {
                                preservedRelocRanges.append({qsizetype(romAt), qsizetype(romAt) + 4});
                                i += 4;
                                continue;
                            }
                            bool hasFixed = false;
                            for (quint32 b = 0; b < 4; ++b)
                                if (isFixedRomWriteByte(qsizetype(romAt + b)) &&
                                    !isSupersedableByte(qsizetype(romAt + b)))
                                    hasFixed = true;
                            throw Error(QString("%1 at %2..%3 while rebinding moved symbol %4 in %5")
                                            .arg(hasFixed ? "Fixed ROM write conflict" : "Live ROM conflict",
                                                 hex(romAt), hex(romAt + 4), entry.symbol, unit));
                        }
                        if (name == ".text") {
                            const quint32 op = word >> 26;
                            if ((op == 0x35U || op == 0x3DU || op == 0x37U || op == 0x3FU) &&
                                (word & 7U) != 0U) {
                                throw Error(QString("Misaligned 64-bit load/store in rebind %1 (%2) at %3: word %4 (symbol %5)")
                                                .arg(scopeId, unit, hex(number(part["address"]) + i),
                                                     hex(word), entry.symbol));
                            }
                        }
                        res.words[number(part["address"]) + i] = word;
                        unitWrites.append({romAt, block.mid(i, 4)});
                    }
                } else if (liveImage && word != u32(*liveImage, romAt)) {
                    if (isProtectedLiveRange(qsizetype(romAt), 4) ||
                        byteInRangeList(qsizetype(romAt), protectedWaveCFunctions)) {
                        preservedRelocRanges.append({qsizetype(romAt), qsizetype(romAt) + 4});
                    } else {
                        if (name == ".text") {
                            const quint32 op = word >> 26;
                            if ((op == 0x35U || op == 0x3DU || op == 0x37U || op == 0x3FU) &&
                                (word & 7U) != 0U) {
                                throw Error(QString("Misaligned 64-bit load/store in rebind %1 (%2) at %3: word %4 (symbol %5)")
                                                .arg(scopeId, unit, hex(number(part["address"]) + i),
                                                     hex(word), entry.symbol));
                            }
                        }
                        res.words[number(part["address"]) + i] = word;
                        unitWrites.append({romAt, block.mid(i, 4)});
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
    res.writes = unitWrites;

    for (const auto &sym : linked.symbols) {
        if (!sym.binding || !sym.size || !input.defined.contains(sym.name) || sym.section == "ABS") continue;
        const auto section = linked.sections.value(sym.section);
        if (sym.value != cat.fallback.value(sym.name) || sym.value < section.address ||
            quint64(sym.value) + sym.size > quint64(section.address) + section.size)
            throw Error("Unexpected projected symbol position for " + sym.name);
        const QString canonicalSection =
            isRodataPartName(sym.section) ? QStringLiteral(".rodata") : sym.section;
        LinkedSymbol outSym{scopeId, unit, sym.name, "GLOBAL", canonicalSection,
                            permission(canonicalSection), sym.value, sym.value, 0, sym.size, {}};
        if (canonicalSection != ".bss") {
            const QByteArray linkedBytes =
                linked.bytes.mid(section.offset + (sym.value - section.address), sym.size);
            outSym.sha256 = composeInPlaceSymbolDigest(
                retailScope, outSym, linkedBytes, unitWrites, true, activeRelocRanges, preservedRelocRanges);
        }
        res.symbols.append(std::move(outSym));
    }
    std::sort(res.symbols.begin(), res.symbols.end(), [](const LinkedSymbol &a, const LinkedSymbol &b) {
        if (a.section != b.section) return a.section < b.section;
        if (a.vram != b.vram) return a.vram < b.vram;
        return a.name < b.name;
    });
    return res;
}

void Build::rebindBatch(Output &out, const QStringList &units, const Addresses &movedExternal,
                        const Addresses &waveCExternal) {
    if (units.isEmpty()) return;
    if (units.size() == 1) {
        rebind(out, units.first(), movedExternal, waveCExternal);
        return;
    }
    struct Job {
        QString unit;
        RebindUnitResult result;
        std::exception_ptr error;
    };
    std::vector<Job> jobs;
    jobs.reserve(size_t(units.size()));
    for (const auto &u : units) jobs.push_back({u, {}, {}});
    std::vector<Job *> ptrs;
    ptrs.reserve(jobs.size());
    for (auto &j : jobs) ptrs.push_back(&j);
    const QString scopeId = out.scope.id;
    QtConcurrent::blockingMap(&pool_, ptrs, [&](Job *job) {
        try {
            job->result = computeRebind(scopeId, job->unit, movedExternal, waveCExternal);
        } catch (...) {
            job->error = std::current_exception();
        }
    });
    for (auto &j : jobs) {
        if (j.error) std::rethrow_exception(j.error);
        for (auto it = j.result.imports.cbegin(); it != j.result.imports.cend(); ++it)
            out.imports[it.key()] = it.value();
        for (auto it = j.result.words.cbegin(); it != j.result.words.cend(); ++it)
            out.words[it.key()] = it.value();
        out.writes += j.result.writes;
        out.symbols += j.result.symbols;
    }
}

void Build::rebind(Output &out, const QString &unit, const Addresses &movedExternal,
                   const Addresses &waveCExternal) {
    auto res = computeRebind(out.scope.id, unit, movedExternal, waveCExternal);
    for (auto it = res.imports.cbegin(); it != res.imports.cend(); ++it)
        out.imports[it.key()] = it.value();
    for (auto it = res.words.cbegin(); it != res.words.cend(); ++it)
        out.words[it.key()] = it.value();
    out.writes += res.writes;
    out.symbols += res.symbols;
}

bool Build::tryLinkScopeInPlace(Output &out, const Addresses &movedExternal, bool useOverflow) {
    const auto id = out.scope.id;
    if (forced.contains(id) || out.scope.start != cat.retail.value(id).start) return false;
    if (useOverflow) {
        linkScopeOverflowSelective(out, movedExternal);
        out.scope.mode = "in-place";
        return true;
    }
    const auto retailScope = cat.retail.value(id);
    const auto waveC = waveCExternalForScope(id);
    Addresses combined = waveC;
    for (auto it = movedExternal.cbegin(); it != movedExternal.cend(); ++it)
        combined[it.key()] = it.value();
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
    for (int inPlacePass = 0; inPlacePass < 2; ++inPlacePass) {
        const Addresses passCombined = combined;
        out.writes.clear();
        out.symbols.clear();
        out.words.clear();
        out.moved.clear();
        QSet<QString> editedRefs;
        for (const auto &unit : std::as_const(scopeUnits)) {
            if (!edits.contains(unit)) continue;
            for (const auto &ref : refs.value(unit)) editedRefs.insert(ref);
            const auto p = cat.units.value(unit);
            const auto unitSlots = cat.inPlaceSlots.value(unit);
            Elf input(raw.value(unit));
            bool rodataSpill = false;
            const auto pinnedVrams =
                allowOverflowArena ? fixedRamPinnedRanges.value(id) : QVector<QPair<quint32, quint32>>{};
            if (!input.fit(p, unitSlots, cat.fixed, pinnedVrams, false)) {
                return false;
            }
            struct InPlaceAttempt {
                Addresses base;
                Elf linked;
                QVector<ShiftableLinkResult::Write> unitWrites;
                bool collidesText = false, collidesRodata = false, collidesData = false;
            };
            auto evaluateInPlace = [&](const Elf &candInput, bool candRodataSpill) -> InPlaceAttempt {
                Addresses base;
                QString script = assignments(out, candInput.refs, combined, p["bindings"].toObject()) + "SECTIONS {\n";
                for (const auto &s : std::as_const(candInput.sections)) {
                    if (!(s.flags & 2) || !s.size) continue;
                    const bool bss = s.name == ".bss";
                    quint32 address = 0;
                    if (bss) {
                        address = number(p["bssContract"].toObject()["staticBaseNumber"]);
                    } else if (candRodataSpill && s.name == ".rodata") {
                        overflowUsed = true;
                        address = reserveOverflowCode(unit + ":.rodata", s.size, s.align, unit);
                    } else {
                        address = unitSlots.value(s.name).vramStart;
                    }
                    base[s.name] = address;
                    script += s.name + " " + hex(address) + (bss ? " (NOLOAD)" : "") + " : { *(" + s.name + ") }\n";
                }
                InPlaceAttempt attempt{base, linkObjects({candInput.bytes}, script + "}\n"), {}, false, false, false};
                for (auto i = attempt.base.cbegin(); i != attempt.base.cend(); ++i) {
                    const auto s = attempt.linked.sections.value(i.key());
                    if (s.address != *i || s.size != candInput.sections.value(i.key()).size)
                        throw Error("In-place section offset drift in " + unit + i.key());
                    if (i.key() == ".bss") continue;
                    if (candRodataSpill && i.key() == ".rodata") continue;
                    const auto slot = unitSlots.value(i.key());
                    auto block = attempt.linked.payload(i.key());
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
                                if (isSupersedableByte(qsizetype(slot.romStart + off + b)))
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
                                if (isProtectedLiveRange(qsizetype(slot.romStart + off), 4))
                                    attempt.collidesText = true;
                                off += 4;
                            }
                            attempt.unitWrites.append({slot.romStart + runStart, block.mid(runStart, off - runStart)});
                        }
                        // Never partially splice Shiftable C words into a function whose live body
                        // already carries non-supersedable Wave C/live edits (e.g. Pass 2 reopen of a
                        // Wave C-replaced function containing retail supersedable data-ref offsets).
                        if (!attempt.collidesText && !attempt.unitWrites.isEmpty()) {
                            for (const auto &sv : p["symbols"].toArray()) {
                                const auto so = sv.toObject();
                                if (so["section"].toString() != ".text") continue;
                                const quint32 fnRom = slot.romStart + number(so["offset"]);
                                const quint32 fnSize = number(so["size"]);
                                if (!fnSize) continue;
                                bool overlapsWrite = false;
                                for (const auto &w : std::as_const(attempt.unitWrites)) {
                                    if (w.offset < fnRom + fnSize &&
                                        quint64(w.offset) + quint64(w.bytes.size()) > fnRom) {
                                        overlapsWrite = true;
                                        break;
                                    }
                                }
                                if (overlapsWrite && hasLiveModifiedRange(qsizetype(fnRom), fnSize)) {
                                    attempt.collidesText = true;
                                    break;
                                }
                            }
                        }
                    } else {
                        auto byteUnchanged = [&](quint32 off) {
                            if (block.at(off) == liveSlice.at(off)) return true;
                            if (block.at(off) != retailSlice.at(off)) return false;
                            return !isSupersedableByte(qsizetype(slot.romStart + off));
                        };
                        bool &sectionCollide = (i.key() == ".rodata") ? attempt.collidesRodata : attempt.collidesData;
                        quint32 off = 0;
                        while (off < slot.bytes) {
                            if (byteUnchanged(off)) {
                                ++off;
                                continue;
                            }
                            const quint32 runStart = off;
                            while (off < slot.bytes && !byteUnchanged(off)) {
                                if (isProtectedLiveByte(qsizetype(slot.romStart + off)))
                                    sectionCollide = true;
                                ++off;
                            }
                            attempt.unitWrites.append({slot.romStart + runStart, block.mid(runStart, off - runStart)});
                        }
                    }
                }
                return attempt;
            };

            auto attempt = evaluateInPlace(input, rodataSpill);
            if (!attempt.collidesText && !attempt.collidesData && attempt.collidesRodata && !rodataSpill) {
                if (allowOverflowArena) {
                    return false;
                }
            }
            if (attempt.collidesText || attempt.collidesRodata || attempt.collidesData) {
                if (allowOverflowArena)
                    return false;
            }
            if (rodataSpill) {
                const auto roSec = attempt.linked.sections.value(".rodata");
                if (roSec.size) {
                    const quint32 off = roSec.address - activeOverflowRamBase;
                    const auto alloc = overflowCodeAllocs.value(unit + ":.rodata");
                    const quint32 clearLen = std::max(roSec.size, alloc.second);
                    if (quint32(overflowCodePayload.size()) < off + clearLen)
                        overflowCodePayload.resize(qsizetype(aligned(off + clearLen, 16)), 0);
                    overflowCodePayload.replace(qsizetype(off), qsizetype(clearLen), QByteArray(qsizetype(clearLen), 0));
                    overflowCodePayload.replace(qsizetype(off), qsizetype(roSec.size), attempt.linked.payload(".rodata"));
                }
            }
            out.writes += attempt.unitWrites;
            verifyLinked64BitLoads(out.scope.id, unit, input, attempt.linked, attempt.base);
            const int symStart = int(out.symbols.size());
            collect(out, input, attempt.linked, unit, attempt.base, rodataSpill);
            for (auto mi = out.moved.cbegin(); mi != out.moved.cend(); ++mi)
                combined[mi.key()] = mi.value();
            for (int si = symStart; si < out.symbols.size(); ++si) {
                auto &sym = out.symbols[si];
                if (sym.section == ".bss") continue;
                const auto part = attempt.linked.sections.value(sym.section);
                const QByteArray linkedBytes =
                    attempt.linked.bytes.mid(part.offset + (sym.vram - part.address), sym.size);
                sym.sha256 = composeInPlaceSymbolDigest(
                    retailScope, sym, linkedBytes, attempt.unitWrites, false);
            }
        }
        bool staleIntraScope = false;
        for (auto mi = out.moved.cbegin(); mi != out.moved.cend(); ++mi) {
            if (editedRefs.contains(mi.key()) && passCombined.value(mi.key()) != mi.value()) {
                staleIntraScope = true;
                break;
            }
        }
        if (!staleIntraScope) break;
    }
    Addresses rebindMoved = movedExternal;
    for (auto mi = out.moved.cbegin(); mi != out.moved.cend(); ++mi)
        rebindMoved[mi.key()] = mi.value();
    callersToBuild.clear();
    for (const auto &unit : std::as_const(scopeUnits)) {
        if (edits.contains(unit)) continue;
        for (const auto &ref : refs.value(unit)) {
            if (rebindMoved.contains(ref)) {
                callersToBuild << unit;
                break;
            }
        }
    }
    prepare(callersToBuild, true);
    rebindBatch(out, callersToBuild, rebindMoved, waveC);
    out.scope.mode = "in-place";
    return true;
}

quint32 Build::retailSectionPhase(const QString &unit, const QString &secName, bool *hasRetail) const {
    if (hasRetail) *hasRetail = false;
    if (secName == ".text" || unit.startsWith("retained:")) {
        if (hasRetail) *hasRetail = true;
        return 0U;
    }
    const auto p = cat.units.value(unit);
    if (p.isEmpty()) return 0U;
    if (secName == ".bss") {
        const auto c = p["bssContract"].toObject();
        if (c["staticBaseNumber"].isDouble() && c["staticBytes"].isDouble() && number(c["staticBytes"]) > 0U) {
            if (hasRetail) *hasRetail = true;
            return number(c["staticBaseNumber"]) & 15U;
        }
        return 0U;
    }
    const auto sl = p["slots"].toObject()[secName].toObject();
    const bool hasAux = p["hasAuxiliaries"].toBool();
    if (secName == ".data" || !hasAux) {
        if (!sl.isEmpty() && number(sl["bytes"]) > 0U) {
            if (hasRetail) *hasRetail = true;
            return number(sl["vramStart"]) & 15U;
        }
        return 0U;
    }
    // For hasAuxiliaries .rodata, raw KMC compilation merges mid-function switch tables
    // (.ro0..roK) with named consts (.rodata) into a single .rodata section, so
    // slots[".rodata"].vramStart corresponds to raw offset minSymOff >= 0 rather than 0.
    quint32 minSymOff = 0xffffffffU;
    for (const auto &sv : p["symbols"].toArray()) {
        const auto so = sv.toObject();
        if (so["section"].toString() != ".rodata") continue;
        const quint32 off = number(so["offset"]);
        minSymOff = std::min(minSymOff, off);
        const QString nm = so["name"].toString();
        if (so["binding"].toInt() != 0 && cat.fallback.contains(nm)) {
            if (hasRetail) *hasRetail = true;
            return (cat.fallback.value(nm) - off) & 15U;
        }
    }
    if (!sl.isEmpty() && number(sl["bytes"]) > 0U && minSymOff != 0xffffffffU) {
        if (hasRetail) *hasRetail = true;
        return (number(sl["vramStart"]) - minSymOff) & 15U;
    }
    const auto pc = p["projectedCaller"].toObject();
    QMap<QString, quint32> partAddr0;
    for (const auto &pv : pc["parts"].toArray()) {
        const auto pt = pv.toObject();
        const QString ps = pt["section"].toString();
        if ((ps == ".rodata" || ps.contains(".ro")) && number(pt["offset"]) == 0U && !partAddr0.contains(ps))
            partAddr0.insert(ps, number(pt["address"]));
    }
    for (const auto &dv : pc["directives"].toArray()) {
        const auto arr = dv.toArray();
        if (arr.size() < 2) continue;
        const QString line = arr.at(1).toString().trimmed();
        if (!line.startsWith(".section ")) continue;
        const int comma = line.indexOf(',');
        const QString sec = (comma > 9 ? line.mid(9, comma - 9) : line.mid(9)).trimmed();
        if (partAddr0.contains(sec)) {
            if (hasRetail) *hasRetail = true;
            return partAddr0.value(sec) & 15U;
        }
    }
    if (!partAddr0.isEmpty()) {
        if (hasRetail) *hasRetail = true;
        return partAddr0.constBegin().value() & 15U;
    }
    return 0U;
}

void Build::verifyLinkedSectionAlignments(const QString &scopeId, const QString &unit, const Elf &input,
                                          const Elf &linked, const Addresses &secBase, bool edited) const {
    Addresses linkedGlobals;
    for (const auto &ls : std::as_const(linked.symbols))
        if (ls.binding) linkedGlobals.insert(ls.name, ls.value);

    const bool isRetained = unit.startsWith("retained:");
    if (isRetained) {
        for (const auto &s : std::as_const(input.symbols)) {
            if (!s.binding || s.name.isEmpty() || s.section == "ABS" || s.section == ".text") continue;
            const quint32 rv = cat.fallback.value(s.name);
            if (!rv) continue;
            const quint32 vram = linkedGlobals.value(s.name);
            if ((vram & 15U) != (rv & 15U)) {
                throw Error(QString("Alignment regression in %1 (%2) for retained symbol %3: "
                                    "retail %4 (mod16=%5), linked %6 (mod16=%7)")
                                .arg(scopeId, unit, s.name, hex(rv))
                                .arg(rv & 15U)
                                .arg(hex(vram))
                                .arg(vram & 15U));
            }
        }
        return;
    }

    const auto p = cat.units.value(unit);
    const bool hasAux = p["hasAuxiliaries"].toBool();
    const auto slotsObj = p["slots"].toObject();
    const auto bssContract = p["bssContract"].toObject();
    const quint32 bssStaticBase =
        bssContract["staticBaseNumber"].isDouble() ? number(bssContract["staticBaseNumber"]) : 0U;

    QMap<QPair<QString, QString>, quint32> retailOffsets;
    QMap<QString, quint32> minAuxOff;
    int rodataPartCount = 0;
    if (hasAux) {
        for (const auto &pv : p["projectedCaller"].toObject()["parts"].toArray()) {
            const QString ps = pv.toObject()["section"].toString();
            if (ps == ".rodata") ++rodataPartCount;
        }
    }
    for (const auto &sv : p["symbols"].toArray()) {
        const auto so = sv.toObject();
        const QString sec = so["section"].toString();
        if (sec != ".rodata" && sec != ".data" && sec != ".bss") continue;
        const quint32 off = number(so["offset"]);
        retailOffsets.insert({sec, so["name"].toString()}, off);
        if (sec == ".rodata")
            minAuxOff[sec] = minAuxOff.contains(sec) ? std::min(minAuxOff.value(sec), off) : off;
    }

    const auto checkAlign = [&](const QString &name, const QString &sec, quint32 rv, quint32 vram,
                                quint32 symSize, quint32 symOff, quint32 secOrigAlign,
                                bool shifted, bool multiPartAuxLocal) {
        if (!rv) return;
        const bool relaxed8Byte = edited && sectionNeeds8ByteAlign(input, sec);
        if (!shifted && !relaxed8Byte) {
            const quint32 mask = multiPartAuxLocal ? 7U : 15U;
            if ((vram & mask) != (rv & mask)) {
                throw Error(QString("Alignment regression in %1 (%2 %3) for %4: "
                                    "retail %5 (mod%8=%6), linked %7 (mod%8=%9)")
                                .arg(scopeId, unit, sec, name, hex(rv))
                                .arg(rv & mask)
                                .arg(hex(vram))
                                .arg(mask + 1U)
                                .arg(vram & mask));
            }
        } else {
            const quint32 rvPow2 = rv & (0U - rv);
            const quint32 cap = symSize >= 8U ? 8U : symSize >= 4U ? 4U : symSize >= 2U ? 2U : 1U;
            const quint32 alignBound = std::max(1U, secOrigAlign);
            const quint32 offPow2 = symOff ? (symOff & (0U - symOff)) : alignBound;
            const quint32 req = std::min(std::min(rvPow2, cap), std::min(alignBound, offPow2));
            if (req > 1U && (vram % req) != 0U) {
                throw Error(QString("Shifted symbol alignment regression in %1 (%2 %3) for %4: "
                                    "retail %5, linked %6 (requires %7-byte alignment)")
                                .arg(scopeId, unit, sec, name, hex(rv), hex(vram))
                                .arg(req));
            }
        }
    };

    QMap<QString, quint32> rawSecAlign;
    if (edited && raw.contains(unit)) {
        const Elf origElf(raw.value(unit));
        for (const auto &secName : {QString(".rodata"), QString(".data"), QString(".bss")})
            rawSecAlign.insert(secName, origElf.sections.value(secName).align);
    }

    for (const auto &s : std::as_const(input.symbols)) {
        if (s.name.isEmpty() || s.name.startsWith("__lc_retail_")) continue;
        if (s.section == "COMMON") {
            const quint32 align = s.value ? s.value : 1U;
            const quint32 vram = linkedGlobals.value(s.name);
            if (vram && (vram % align) != 0U) {
                throw Error(QString("COMMON alignment regression in %1 (%2) for %3: %4 not %5-byte aligned")
                                .arg(scopeId, unit, s.name, hex(vram))
                                .arg(align));
            }
            continue;
        }
        if (s.section != ".rodata" && s.section != ".data" && s.section != ".bss") continue;
        if (!secBase.contains(s.section)) continue;
        if (!s.binding && (!s.size || (s.type != 1 && s.type != 2))) continue;

        const quint32 vram = s.binding ? linkedGlobals.value(s.name) : (secBase.value(s.section) + s.value);
        if (!vram) continue;
        const bool hasRetailOff = retailOffsets.contains({s.section, s.name});
        const quint32 retailOff = retailOffsets.value({s.section, s.name}, 0U);
        const bool shifted = edited && (!hasRetailOff || s.value != retailOff);
        const quint32 origAlign = rawSecAlign.value(s.section, input.sections.value(s.section).align);

        if (s.binding) {
            const quint32 rv = cat.fallback.value(s.name);
            if (rv) {
                checkAlign(s.name, s.section, rv, vram, s.size, s.value, origAlign, shifted, false);
            } else if (edited) {
                const auto slotObj = slotsObj[s.section].toObject();
                const quint32 retailSlotAlign =
                    (s.section == ".bss" || !slotObj["align"].isDouble()) ? 4U : number(slotObj["align"]);
                if (origAlign >= 8U && origAlign > retailSlotAlign &&
                    s.size >= 8U && (s.value % 8U) == 0U && (vram % 8U) != 0U) {
                    throw Error(QString("New 8-byte aligned symbol %1 in edited %2 (%3) landed at %4 "
                                        "(section phase incompatible with 8-byte alignment)")
                                    .arg(s.name, unit, s.section, hex(vram)));
                }
            }
        } else if (hasRetailOff) {
            quint32 rv = 0;
            bool multiPartAuxLocal = false;
            if (s.section == ".bss") {
                if (bssStaticBase) rv = bssStaticBase + retailOff;
            } else {
                const auto sl = slotsObj[s.section].toObject();
                if (!sl.isEmpty() && number(sl["bytes"]) > 0U) {
                    const quint32 base = number(sl["vramStart"]);
                    if (hasAux && s.section == ".rodata") {
                        const quint32 mo = minAuxOff.value(".rodata", 0U);
                        rv = base + (retailOff >= mo ? (retailOff - mo) : retailOff);
                        multiPartAuxLocal = (rodataPartCount > 1);
                    } else {
                        rv = base + retailOff;
                    }
                }
            }
            if (rv) checkAlign(s.name, s.section, rv, vram, s.size, s.value, origAlign, shifted, multiPartAuxLocal);
        } else if (edited) {
            const auto slotObj = slotsObj[s.section].toObject();
            const quint32 retailSlotAlign =
                (s.section == ".bss" || !slotObj["align"].isDouble()) ? 4U : number(slotObj["align"]);
            if (origAlign >= 8U && origAlign > retailSlotAlign &&
                s.size >= 8U && (s.value % 8U) == 0U && (vram % 8U) != 0U) {
                throw Error(QString("New local 8-byte aligned symbol %1 in edited %2 (%3) landed at %4 "
                                    "(section phase incompatible with 8-byte alignment)")
                                .arg(s.name, unit, s.section, hex(vram)));
            }
        }
    }
}

void Build::verifyLinked64BitLoads(const QString &scopeId, const QString &unit, const Elf &input,
                                   const Elf &linked, const Addresses &secBase) const {
    for (const auto &rel : std::as_const(input.relocations)) {
        if (rel.type != 6U) continue; // R_MIPS_LO16
        if (rel.section != ".text" && !rel.section.startsWith(".text.")) continue;
        if (!secBase.contains(rel.section)) continue;
        const quint32 pc = secBase.value(rel.section) + rel.offset;
        const auto linkedSec = linked.sections.contains(rel.section)
                                   ? linked.sections.value(rel.section)
                                   : linked.sections.value(".text");
        if (!linkedSec.size || pc < linkedSec.address ||
            quint64(pc) + 4U > quint64(linkedSec.address) + linkedSec.size)
            continue;
        const quint32 w = u32(linked.bytes, linkedSec.offset + (pc - linkedSec.address));
        const quint32 op = w >> 26;
        // MIPS 64-bit memory ops: ldc1 (0x35), sdc1 (0x3D), ld (0x37), sd (0x3F).
        // Because R_MIPS_HI16 adds a multiple of 0x10000 (0 mod 8), the low 3 bits of
        // the signed 16-bit immediate in R_MIPS_LO16 determine target alignment mod 8.
        if ((op == 0x35U || op == 0x3DU || op == 0x37U || op == 0x3FU) && (w & 7U) != 0U) {
            const char *mnem = op == 0x35U ? "ldc1" : op == 0x3DU ? "sdc1" : op == 0x37U ? "ld" : "sd";
            throw Error(QString("Misaligned 64-bit %1 instruction in %2 (%3) at PC %4: word %5 "
                                "(target %6%7, low3=%8 != 0)")
                            .arg(mnem, scopeId, unit, hex(pc), hex(w), rel.target,
                                 rel.symbol.isEmpty() ? QString() : (" " + rel.symbol))
                            .arg(w & 7U));
        }
    }
}

quint32 Build::reserveOverflowCode(const QString &key, quint32 size, quint32 align, const QString &unit,
                                   quint32 phase) {
    phase &= 15U;
    const quint32 phasePow2 = phase ? (phase & (0U - phase)) : 16U;
    const quint32 effAlign = phase ? std::min(std::max(1U, align), phasePow2) : std::max(16U, align);
    if (overflowCodeAllocs.contains(key)) {
        const auto prev = overflowCodeAllocs.value(key);
        if (size <= prev.second && (prev.first & 15U) == phase && (prev.first % effAlign) == 0U)
            return prev.first;
    }
    quint32 addr = phase ? aligned(overflowCodeCursor, effAlign) : aligned(overflowCodeCursor, std::max(16U, align));
    if (phase) {
        addr += (phase - (addr & 15U)) & 15U;
    }
    const quint32 limit = overflowIn4mb ? overflowBssFloor : activeOverflowCodeLimit;
    if (quint64(addr) + size > limit) {
        if (overflowIn4mb)
            throw OverflowTierFull{unit, size};
        throw Error("Overflow code arena exhausted (> 1.47 MiB) while linking " + unit);
    }
    const quint32 endCursor = aligned(addr + size, 16);
    const quint32 capacity = endCursor - addr;
    overflowCodeCursor = endCursor;
    overflowCodeAllocs.insert(key, {addr, capacity});
    return addr;
}

quint32 Build::reserveOverflowBss(const QString &key, quint32 size, quint32 align, const QString &unit,
                                  quint32 phase) {
    phase &= 15U;
    const quint32 phasePow2 = phase ? (phase & (0U - phase)) : 16U;
    const quint32 effAlign = phase ? std::min(std::max(1U, align), phasePow2) : std::max(16U, align);
    if (overflowBssAllocs.contains(key)) {
        const auto prev = overflowBssAllocs.value(key);
        if (size <= prev.second && (prev.first & 15U) == phase && (prev.first % effAlign) == 0U)
            return prev.first;
    }
    quint32 addr = 0;
    quint32 capacity = 0;
    const quint32 reserved = aligned(size, 16);
    if (overflowIn4mb) {
        const quint32 oldFloor = overflowBssFloor;
        if (size > oldFloor - activeOverflowRamBase)
            throw OverflowTierFull{unit, size};
        if (phase) {
            quint32 blockBase = (oldFloor - size) & ~15U;
            addr = blockBase + phase;
            if (addr + size > oldFloor) {
                if (blockBase < activeOverflowRamBase + 16U)
                    throw OverflowTierFull{unit, size};
                blockBase -= 16U;
                addr = blockBase + phase;
            }
            if (blockBase < overflowCodeCursor)
                throw OverflowTierFull{unit, size};
            overflowBssFloor = blockBase;
            capacity = oldFloor - addr;
        } else {
            const quint32 alignVal = std::max(16U, align);
            if (reserved > oldFloor - activeOverflowRamBase)
                throw OverflowTierFull{unit, reserved};
            addr = (oldFloor - reserved) & ~(alignVal - 1U);
            if (addr < overflowCodeCursor)
                throw OverflowTierFull{unit, reserved};
            overflowBssFloor = addr;
            capacity = oldFloor - addr;
        }
    } else {
        addr = phase ? aligned(overflowBssCursor, effAlign) : aligned(overflowBssCursor, std::max(16U, align));
        if (phase) addr += (phase - (addr & 15U)) & 15U;
        const quint32 endCursor = aligned(addr + size, 16);
        if (quint64(endCursor) > activeOverflowBssLimit)
            throw Error("Overflow BSS arena exhausted (> 64 KiB) while linking " + unit);
        capacity = endCursor - addr;
        overflowBssCursor = endCursor;
    }
    overflowBssAllocs.insert(key, {addr, capacity});
    return addr;
}

void Build::linkScopeOverflowSelective(Output &out, const Addresses &movedExternal) {
    const auto id = out.scope.id;
    const auto retailScope = cat.retail.value(id);
    const auto waveC = waveCExternalForScope(id);
    const auto pinnedVrams = fixedRamPinnedRanges.value(id);

    Addresses baseCombined = waveC;
    for (auto it = movedExternal.cbegin(); it != movedExternal.cend(); ++it)
        baseCombined[it.key()] = it.value();

    // Order edited units in scope S deterministically, respecting intra-scope dependencies on new helpers.
    QStringList scopeUnits = cat.byScope.value(id);
    QStringList editedUnits;
    for (const auto &u : std::as_const(scopeUnits))
        if (edits.contains(u))
            editedUnits << u;
    QMap<QString, QSet<QString>> intraDeps;
    for (const auto &unit : std::as_const(editedUnits)) {
        for (const auto &sym : refs.value(unit)) {
            if (cat.fallback.contains(sym)) continue;
            const auto prov = symbolProviders.value(sym);
            if (!prov.isEmpty() && prov != unit && edits.contains(prov) &&
                cat.units.value(prov)["scope"].toString() == id)
                intraDeps[unit].insert(prov);
        }
    }
    if (!intraDeps.isEmpty()) {
        for (int iter = 0; iter < editedUnits.size(); ++iter) {
            bool swapped = false;
            for (int i = 0; i < editedUnits.size(); ++i) {
                const auto &deps = intraDeps.value(editedUnits[i]);
                for (int j = i + 1; j < editedUnits.size(); ++j) {
                    if (deps.contains(editedUnits[j])) {
                        const QString prov = editedUnits.takeAt(j);
                        editedUnits.insert(i, prov);
                        swapped = true;
                        break;
                    }
                }
                if (swapped) break;
            }
            if (!swapped) break;
        }
    }

    prepare(editedUnits, false);

    // Build same-scope owned symbol address set (strictly scoped to S; avoids overlay-window false positives).
    QSet<quint32> scopeOwnedAddrs;
    for (const auto &uName : std::as_const(scopeUnits)) {
        const auto pu = cat.units.value(uName);
        const auto uSlots = cat.inPlaceSlots.value(uName);
        QMap<QString, quint32> symVrams;
        for (const auto &sv : pu["symbols"].toArray()) {
            const auto so = sv.toObject();
            const auto sec = so["section"].toString();
            if (sec == ".bss") continue;
            const auto sl = uSlots.value(sec);
            if (sl.bytes) {
                const quint32 v = sl.vramStart + number(so["offset"]);
                scopeOwnedAddrs.insert(v);
                symVrams.insert(so["name"].toString(), v);
            }
        }
        const auto aliases = pu["aliases"].toObject();
        for (auto ai = aliases.begin(); ai != aliases.end(); ++ai) {
            const auto a = ai->toObject();
            const auto targetName = a["symbol"].toString();
            if (symVrams.contains(targetName))
                scopeOwnedAddrs.insert(symVrams.value(targetName) + number(a["offset"]));
        }
        const auto fnSpans = pu["functionSpans"].toObject();
        for (auto fi = fnSpans.begin(); fi != fnSpans.end(); ++fi) {
            const quint32 fv = cat.fallback.value(fi.key());
            if (fv) scopeOwnedAddrs.insert(fv);
        }
    }
    {
        const auto bounds = cat.metadata.value(id)["boundaries"].toObject();
        for (auto bi = bounds.begin(); bi != bounds.end(); ++bi) {
            const auto bv = cat.fallback.value(bi.key());
            if (bv) scopeOwnedAddrs.insert(bv);
        }
    }

    struct FuncPlan {
        enum class State { PreserveLiveOnly, TryInPlace, NeedsRelocation };
        int unitIdx = -1;
        QString unit, name, secName;
        bool isGlobal = false, hasRetailSlot = false;
        quint32 retailVram = 0, retailRom = 0, retailSize = 0;
        quint32 newSize = 0, align = 4;
        bool hasNonZeroAlias = false, hasInteriorSymbol = false;
        bool isProtectedBody = false, hasLiveModifiedBody = false;
        bool overlapsPinnedRam = false;
        bool modifiedLiveCollision = false;
        State state = State::TryInPlace;
        quint32 placedVram = 0, placedRom = 0;
        bool inDeadHole = false, inOverflow = false;
    };
    struct NewCommonSpec {
        QString name;
        quint32 symAt = 0, size = 0, align = 1;
    };
    struct UnitWork {
        QString unit;
        QJsonObject p;
        QMap<QString, InPlaceSlot> unitSlots;
        QByteArray baseBytes;
        QVector<NewCommonSpec> newCommons;
        QVector<int> funcIndices;
    };

    QVector<UnitWork> unitWorks;
    QVector<FuncPlan> funcs;
    unitWorks.reserve(editedUnits.size());

    for (int ui = 0; ui < editedUnits.size(); ++ui) {
        const auto &unit = editedUnits.at(ui);
        UnitWork uw;
        uw.unit = unit;
        uw.p = cat.units.value(unit);
        uw.unitSlots = cat.inPlaceSlots.value(unit);
        uw.baseBytes = splitRaw.value(unit);
        const auto slotsObj = uw.p["slots"].toObject();
        {
            Elf e(uw.baseBytes, false, false, true);
            if (e.sections.value(".text").size != 0)
                throw Error("Unpartitioned .text bytes in split unit " + unit);
            QMap<QString, QJsonObject> commonSpecs;
            for (const auto &v : uw.p["bssContract"].toObject()["commonSymbols"].toArray()) {
                const auto o = v.toObject();
                commonSpecs.insert(o["symbol"].toString(), o);
            }
            for (const auto &sym : std::as_const(e.symbols)) {
                if (sym.section != "COMMON") continue;
                if (commonSpecs.contains(sym.name)) {
                    const auto spec = commonSpecs.value(sym.name);
                    if (sym.size > number(spec["bytes"]))
                        throw Error("Overflow COMMON symbol grew beyond retail slot: " + sym.name + " in " + unit);
                    const quint32 addr = baseCombined.value(sym.name, number(spec["vram"]));
                    put32(uw.baseBytes, sym.at + 4, addr);
                    put16(uw.baseBytes, sym.at + 14, 0xfff1);
                } else {
                    uw.newCommons.append({sym.name, sym.at, sym.size, sym.value ? sym.value : 1U});
                }
            }
            for (const auto *secName : {".rodata", ".data"}) {
                const QString name = QString::fromLatin1(secName);
                auto s = e.sections.value(name);
                if (!s.size) continue;
                const auto sl = slotsObj[name].toObject();
                const auto slot = uw.unitSlots.value(name);
                const quint32 retailBytes = !sl.isEmpty() ? number(sl["bytes"]) : slot.bytes;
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
                        put32(uw.baseBytes, s.header + 20, retailBytes);
                    }
                }
                if (slot.bytes && s.size <= slot.bytes && s.align > 1) {
                    const quint32 floorAlign = sectionNeeds8ByteAlign(e, name) ? 8U : 1U;
                    quint32 a = s.align;
                    while (a > floorAlign && (slot.vramStart % a)) a >>= 1;
                    if (a != s.align) put32(uw.baseBytes, s.header + 32, a);
                }
            }
            if (auto bss = e.sections.value(".bss"); bss.size) {
                const auto contract = uw.p["bssContract"].toObject();
                const quint32 staticBase = contract["staticBaseNumber"].isNull() ? 0U : number(contract["staticBaseNumber"]);
                const quint32 staticBytes = number(contract["staticBytes"]);
                if (staticBytes > 0 && staticBytes < bss.size) {
                    bool safe = true;
                    for (const auto &sym : std::as_const(e.symbols))
                        if (sym.section == ".bss" && (sym.value >= staticBytes || sym.value + sym.size > staticBytes))
                            safe = false;
                    if (safe) {
                        bss.size = staticBytes;
                        put32(uw.baseBytes, bss.header + 20, staticBytes);
                    }
                }
                if (staticBase && bss.size <= staticBytes && bss.align > 1) {
                    const quint32 floorAlign = sectionNeeds8ByteAlign(e, ".bss") ? 8U : 1U;
                    quint32 a = bss.align;
                    while (a > floorAlign && (staticBase % a)) a >>= 1;
                    if (a != bss.align) put32(uw.baseBytes, bss.header + 32, a);
                }
            }

            QMap<QString, QJsonObject> retailTextSyms;
            for (const auto &sv : uw.p["symbols"].toArray()) {
                const auto so = sv.toObject();
                if (so["section"].toString() == ".text")
                    retailTextSyms.insert(so["name"].toString(), so);
            }
            QSet<QString> nonZeroAliasedFns;
            const auto aliases = uw.p["aliases"].toObject();
            for (auto ai = aliases.begin(); ai != aliases.end(); ++ai) {
                const auto a = ai->toObject();
                if (number(a["offset"]) > 0)
                    nonZeroAliasedFns.insert(a["symbol"].toString());
            }
            const auto textSlot = uw.unitSlots.value(".text");

            QStringList fnSecs;
            for (auto si = e.sections.cbegin(); si != e.sections.cend(); ++si)
                if (si.key().startsWith(".text.") && si.value().size > 0)
                    fnSecs << si.key();
            fnSecs.sort();

            for (const auto &secName : std::as_const(fnSecs)) {
                const auto sec = e.sections.value(secName);
                const QString fnName = secName.mid(6);
                FuncPlan fp;
                fp.unitIdx = ui;
                fp.unit = unit;
                fp.name = fnName;
                fp.secName = secName;
                fp.newSize = sec.size;
                fp.align = std::max(4U, sec.align);
                for (const auto &sym : std::as_const(e.symbols)) {
                    if (sym.section == secName && sym.name == fnName) {
                        fp.isGlobal = (sym.binding != 0);
                        break;
                    }
                }
                if (retailTextSyms.contains(fnName) && textSlot.bytes) {
                    const auto rSym = retailTextSyms.value(fnName);
                    fp.hasRetailSlot = true;
                    fp.retailVram = textSlot.vramStart + number(rSym["offset"]);
                    fp.retailRom = retailScope.romStart + (fp.retailVram - retailScope.start);
                    fp.retailSize = number(rSym["size"]);
                    fp.hasNonZeroAlias = nonZeroAliasedFns.contains(fnName);
                    for (const quint32 addr : std::as_const(scopeOwnedAddrs)) {
                        if (addr > fp.retailVram && addr < fp.retailVram + fp.retailSize) {
                            fp.hasInteriorSymbol = true;
                            break;
                        }
                    }
                    fp.isProtectedBody = isProtectedLiveRange(qsizetype(fp.retailRom), fp.retailSize);
                    fp.hasLiveModifiedBody = hasLiveModifiedRange(qsizetype(fp.retailRom), fp.retailSize);
                    const quint64 fnEnd = quint64(fp.retailVram) + std::max<quint32>(fp.retailSize, 1U);
                    for (const auto &[pStart, pBytes] : std::as_const(pinnedVrams)) {
                        if (pStart < fnEnd && quint64(pStart) + pBytes > fp.retailVram) {
                            fp.overlapsPinnedRam = true;
                            break;
                        }
                    }
                }
                if (fp.hasRetailSlot &&
                    (fp.hasLiveModifiedBody ? (fp.newSize != fp.retailSize)
                                            : (fp.isProtectedBody && fp.newSize > fp.retailSize))) {
                    fp.state = FuncPlan::State::PreserveLiveOnly;
                } else if (fp.hasRetailSlot && fp.newSize <= fp.retailSize) {
                    fp.state = FuncPlan::State::TryInPlace;
                } else {
                    if (fp.hasRetailSlot && fp.retailSize < 8)
                        throw Error("Retail function too small for trampoline: " + fp.name + " in " + unit);
                    fp.state = FuncPlan::State::NeedsRelocation;
                }
                uw.funcIndices.append(int(funcs.size()));
                funcs.append(std::move(fp));
            }
        }
        unitWorks.append(std::move(uw));
    }

    // Snapshot overflow cursors so scope-local retries never leak allocations or dirty payload bytes.
    const bool snapOverflowUsed = overflowUsed;
    const quint32 snapCodeCursor = overflowCodeCursor;
    const auto snapCodeAllocs = overflowCodeAllocs;
    const quint32 snapBssCursor = overflowBssCursor;
    const quint32 snapBssFloor = overflowBssFloor;
    const auto snapBssAllocs = overflowBssAllocs;

    struct LinkedUnitResult {
        QByteArray workBytes;
        Elf input;
        Elf linked;
        Addresses secBase;
        bool hasRodata = false, hasData = false, hasBss = false;
        bool rodataInOverflow = false, rodataInDeadHole = false, dataInOverflow = false, bssInOverflow = false;
        quint32 rodataRom = 0;
    };

    struct DeadHole {
        int donorIdx = -1;
        QString donorUnit, donorName;
        quint32 vram = 0, rom = 0, free = 0;
    };
    QVector<DeadHole> finalHoles;
    Addresses combined = baseCombined;
    Addresses spilledRodataMoved;
    Addresses scopeMoved;
    QVector<LinkedUnitResult> linkedUnits;
    const int maxRetries = std::max(6, int(funcs.size()) + int(unitWorks.size()) + 4);
    for (int retry = 0; retry < maxRetries; ++retry) {
        overflowUsed = snapOverflowUsed;
        overflowCodeCursor = snapCodeCursor;
        overflowCodeAllocs = snapCodeAllocs;
        overflowBssCursor = snapBssCursor;
        overflowBssFloor = snapBssFloor;
        overflowBssAllocs = snapBssAllocs;
        combined = baseCombined;
        for (auto sri = spilledRodataMoved.cbegin(); sri != spilledRodataMoved.cend(); ++sri)
            combined[sri.key()] = sri.value();
        scopeMoved.clear();
        linkedUnits.clear();

        QVector<DeadHole> holes;
        QVector<int> relocIndices;
        for (int fi = 0; fi < funcs.size(); ++fi) {
            auto &f = funcs[fi];
            f.inDeadHole = false;
            f.inOverflow = false;
            if (f.state == FuncPlan::State::PreserveLiveOnly || f.state == FuncPlan::State::TryInPlace) {
                f.placedVram = f.retailVram;
                f.placedRom = f.retailRom;
                if (f.state == FuncPlan::State::TryInPlace && f.hasRetailSlot &&
                    !f.hasNonZeroAlias && !f.hasInteriorSymbol && !f.isProtectedBody &&
                    !f.overlapsPinnedRam && !f.hasLiveModifiedBody) {
                    const quint32 tailOff = aligned(f.newSize, 4);
                    if (f.retailSize >= tailOff + 8U) {
                        holes.append({fi, f.unit, f.name, f.retailVram + tailOff,
                                      f.retailRom + tailOff, f.retailSize - tailOff});
                    }
                }
            } else {
                relocIndices.append(fi);
                if (f.hasRetailSlot && f.retailSize >= 16 && !f.hasNonZeroAlias &&
                    !f.hasInteriorSymbol && !f.isProtectedBody && !f.overlapsPinnedRam) {
                    holes.append({fi, f.unit, f.name, f.retailVram + 8U, f.retailRom + 8U, f.retailSize - 8U});
                }
            }
        }
        std::sort(holes.begin(), holes.end(), [](const DeadHole &a, const DeadHole &b) {
            return a.free != b.free ? a.free > b.free : a.vram < b.vram;
        });
        std::sort(relocIndices.begin(), relocIndices.end(), [&](int a, int b) {
            const auto &fa = funcs.at(a), &fb = funcs.at(b);
            if (fa.newSize != fb.newSize) return fa.newSize > fb.newSize;
            if (fa.unit != fb.unit) return fa.unit < fb.unit;
            return fa.name < fb.name;
        });

        for (const int fi : std::as_const(relocIndices)) {
            auto &f = funcs[fi];
            bool allowHole = true;
            if (!f.hasRetailSlot && f.isGlobal) {
                for (const auto &cUnit : callers.value(f.name)) {
                    if (cat.units.value(cUnit)["scope"].toString() != id) {
                        allowHole = false;
                        break;
                    }
                }
            }
            const quint32 reqAlign = std::max(4U, f.align);
            const quint32 needed = aligned(f.newSize, 4);
            int bestHole = -1;
            quint32 bestSlack = 0xffffffffU;
            if (allowHole) {
                for (int hi = 0; hi < holes.size(); ++hi) {
                    const auto &h = holes.at(hi);
                    const quint32 pad = aligned(h.vram, reqAlign) - h.vram;
                    if (pad + needed <= h.free) {
                        const quint32 slack = h.free - (pad + needed);
                        if (bestHole < 0 || slack < bestSlack) {
                            bestHole = hi;
                            bestSlack = slack;
                        }
                    }
                }
            }
            if (bestHole >= 0) {
                auto &h = holes[bestHole];
                const quint32 pad = aligned(h.vram, reqAlign) - h.vram;
                f.placedVram = h.vram + pad;
                f.placedRom = h.rom + pad;
                f.inDeadHole = true;
                h.vram += pad + needed;
                h.rom += pad + needed;
                h.free -= pad + needed;
            } else {
                overflowUsed = true;
                f.placedVram = reserveOverflowCode(f.unit + ":" + f.secName, f.newSize, reqAlign, f.unit);
                f.placedRom = 0;
                f.inOverflow = true;
            }
            if (!f.hasRetailSlot && f.isGlobal) {
                combined[f.name] = f.placedVram;
                scopeMoved[f.name] = f.placedVram;
            }
        }

        bool retryScope = false;
        linkedUnits.reserve(unitWorks.size());

        for (int ui = 0; ui < unitWorks.size() && !retryScope; ++ui) {
            const auto &uw = unitWorks.at(ui);
            QByteArray workBytes = uw.baseBytes;
            for (const auto &nc : uw.newCommons) {
                overflowUsed = true;
                const quint32 addr = reserveOverflowBss(uw.unit + ":COMMON:" + nc.name, nc.size, nc.align, uw.unit);
                put32(workBytes, nc.symAt + 4, addr);
                put16(workBytes, nc.symAt + 14, 0xfff1);
            }
            QMap<QString, int> fnBySec;
            QMap<QString, int> preserveBySec;
            for (const int fi : uw.funcIndices) {
                const auto &f = funcs.at(fi);
                fnBySec.insert(f.secName, fi);
                if (f.state == FuncPlan::State::PreserveLiveOnly) {
                    preserveBySec.insert(f.secName, fi);
                    if (f.newSize > f.retailSize)
                        truncateFunctionSectionForPreservedLive(workBytes, f.secName);
                }
            }

            // Adjust .rodata/.data R_MIPS_32 addends targeting any PreserveLiveOnly function
            // so ld resolves switch jump tables and callbacks to exact liveWord.
            bool hasPreservedRodataReloc = false, hasPreservedDataReloc = false;
            if (!preserveBySec.isEmpty()) {
                const Elf preInput(workBytes, false, false, true);
                QMap<QPair<QString, QString>, quint32> preSymOff;
                for (const auto &s : std::as_const(preInput.symbols))
                    if (!s.name.isEmpty() && !s.section.isEmpty() && s.section != "COMMON" && s.section != "ABS")
                        preSymOff.insert({s.section, s.name}, s.value);
                for (const auto &rel : std::as_const(preInput.relocations)) {
                    if ((rel.section != ".rodata" && rel.section != ".data") || rel.type != 2U)
                        continue;
                    if (!preserveBySec.contains(rel.target))
                        continue;
                    if (rel.section == ".rodata") hasPreservedRodataReloc = true;
                    else hasPreservedDataReloc = true;
                    const auto slot = uw.unitSlots.value(rel.section);
                    const auto sec = preInput.sections.value(rel.section);
                    // 1:1 retail offset correspondence only holds when section size is unchanged.
                    if (!slot.bytes || sec.size != slot.bytes || rel.offset + 4U > slot.bytes)
                        continue;
                    const auto &pFn = funcs.at(preserveBySec.value(rel.target));
                    const quint32 symOff = rel.symbol.isEmpty() ? 0U : preSymOff.value({rel.target, rel.symbol}, 0U);
                    const quint32 liveWord = liveImage ? u32(*liveImage, slot.romStart + rel.offset)
                                                       : u32(retail, slot.romStart + rel.offset);
                    put32(workBytes, sec.offset + rel.offset, liveWord - (pFn.retailVram + symOff));
                }
            }

            Elf input(workBytes, false, false, true);
            const auto bindings = uw.p["bindings"].toObject();
            const bool hasRodata = input.sections.value(".rodata").size != 0;
            const bool hasData = input.sections.value(".data").size != 0;
            const bool hasBss = input.sections.value(".bss").size != 0;

            // Precompute local/global symbol offsets inside input sections for exact R_MIPS_32 prediction.
            QMap<QPair<QString, QString>, quint32> symOffInSec;
            for (const auto &s : std::as_const(input.symbols))
                if (!s.name.isEmpty() && !s.section.isEmpty() && s.section != "COMMON" && s.section != "ABS")
                    symOffInSec.insert({s.section, s.name}, s.value);

            Addresses secBase;
            bool rodataInOverflow = false, rodataInDeadHole = false, dataInOverflow = false, bssInOverflow = false;
            quint32 rodataRom = 0;
            const auto bssContract = uw.p["bssContract"].toObject();
            const quint32 bssStaticBase =
                bssContract["staticBaseNumber"].isNull() ? 0U : number(bssContract["staticBaseNumber"]);
            const quint32 bssStaticBytes = number(bssContract["staticBytes"]);
            const auto bssSec = input.sections.value(".bss");
            const bool bssAlignFitsRetail =
                !hasBss || (bssSec.align < 8U) || (bssStaticBase && (bssStaticBase % bssSec.align) == 0U);
            const bool bssFitsRetail = !hasBss || (bssStaticBase && bssSec.size <= bssStaticBytes && bssAlignFitsRetail);

            auto retailSectionCollidesLive = [&](const QString &secName, const InPlaceSlot &slot) {
                if (!slot.bytes) return false;
                auto pay = input.payload(secName);
                pay.resize(qsizetype(slot.bytes), 0);
                QByteArray relocMask(qsizetype(slot.bytes), 0);
                for (const auto &rel : std::as_const(input.relocations)) {
                    if (rel.section != secName) continue;
                    for (quint32 b = 0; b < 4 && rel.offset + b < slot.bytes; ++b)
                        relocMask[qsizetype(rel.offset + b)] = 1;
                    if (rel.offset + 4U > slot.bytes) continue;
                    const quint32 romAt = slot.romStart + rel.offset;
                    if (!isProtectedLiveRange(qsizetype(romAt), 4)) continue;
                    if (rel.type != 2U) return true;
                    quint32 symBase = 0;
                    bool resolved = false;
                    const quint32 symOff = rel.symbol.isEmpty() ? 0U : symOffInSec.value({rel.target, rel.symbol}, 0U);
                    if (rel.target.startsWith(".text.") && fnBySec.contains(rel.target)) {
                        symBase = funcs.at(fnBySec.value(rel.target)).placedVram + symOff;
                        resolved = true;
                    } else if (rel.target == ".rodata") {
                        const quint32 roBase = (rodataInOverflow || rodataInDeadHole)
                                                   ? secBase.value(".rodata")
                                                   : uw.unitSlots.value(".rodata").vramStart;
                        if (roBase) {
                            symBase = roBase + symOff;
                            resolved = true;
                        }
                    } else if (rel.target == ".data") {
                        const quint32 daBase = (secName == ".data") ? slot.vramStart
                                                                    : uw.unitSlots.value(".data").vramStart;
                        if (daBase) {
                            symBase = daBase + symOff;
                            resolved = true;
                        }
                    } else if (rel.target == ".bss") {
                        if (bssFitsRetail && bssStaticBase) {
                            symBase = bssStaticBase + symOff;
                            resolved = true;
                        }
                    } else if (rel.target.isEmpty() && !rel.symbol.isEmpty()) {
                        if (combined.contains(rel.symbol)) {
                            symBase = combined.value(rel.symbol);
                            resolved = true;
                        } else if (bindings.contains(rel.symbol)) {
                            symBase = number(bindings[rel.symbol]);
                            resolved = true;
                        } else if (cat.fallback.contains(rel.symbol)) {
                            symBase = cat.fallback.value(rel.symbol);
                            resolved = true;
                        }
                    }
                    if (!resolved) return true;
                    const quint32 expectedWord = symBase + u32(pay, rel.offset);
                    const quint32 liveWord = liveImage ? u32(*liveImage, romAt) : u32(retail, romAt);
                    const quint32 retailWord = u32(retail, romAt);
                    bool hasSup = false;
                    for (quint32 b = 0; b < 4; ++b)
                        if (isSupersedableByte(qsizetype(romAt + b))) hasSup = true;
                    if (expectedWord != liveWord && (expectedWord != retailWord || hasSup))
                        return true;
                }
                const auto retailSlice = retail.mid(qsizetype(slot.romStart), qsizetype(slot.bytes));
                const auto liveSlice = liveImage ? liveImage->mid(qsizetype(slot.romStart), qsizetype(slot.bytes)) : retailSlice;
                for (quint32 off = 0; off < slot.bytes; ++off) {
                    if (relocMask.at(qsizetype(off))) continue;
                    const char byte = pay.at(qsizetype(off));
                    if (byte == liveSlice.at(qsizetype(off))) continue;
                    if (byte == retailSlice.at(qsizetype(off)) && !isSupersedableByte(qsizetype(slot.romStart + off)))
                        continue;
                    if (isProtectedLiveByte(qsizetype(slot.romStart + off)))
                        return true;
                }
                return false;
            };

            QString script = "OUTPUT_ARCH(mips)\n" + assignments(out, input.refs, combined, bindings);
            script += "SECTIONS {\n";

            // Sort .text.<fn> sections by ascending VMA for compact GNU ld 2.6 segment layout.
            QVector<int> sortedFns = uw.funcIndices;
            std::sort(sortedFns.begin(), sortedFns.end(), [&](int a, int b) {
                const auto &fa = funcs.at(a), &fb = funcs.at(b);
                return fa.placedVram != fb.placedVram ? fa.placedVram < fb.placedVram : fa.secName < fb.secName;
            });
            for (const int fi : std::as_const(sortedFns)) {
                const auto &f = funcs.at(fi);
                secBase[f.secName] = f.placedVram;
                script += f.secName + " " + hex(f.placedVram) + " : { *(" + f.secName + ") }\n";
            }

            const auto unitAliases = uw.p["aliases"].toObject();
            auto checkUnmovableDataOrBss = [&](const QString &symName, const QString &secLabel) {
                if (cat.fixed.contains(symName))
                    throw Error("Overflow " + secLabel + " cannot move early-boot symbol " + symName + " in " + uw.unit);
                for (const auto &c : callers.value(symName))
                    if (c != uw.unit)
                        throw Error("Overflow " + secLabel + " cannot move externally referenced symbol " + symName + " in " + uw.unit);
            };
            auto clampSectionAlignTo = [&](const QString &secName, quint32 maxAlign) {
                const auto sec = input.sections.value(secName);
                if (sec.header && sec.align > maxAlign) {
                    put32(workBytes, sec.header + 32, maxAlign);
                    input.sections[secName].align = maxAlign;
                    put32(input.bytes, sec.header + 32, maxAlign);
                }
            };
            auto clampSectionAlignForPhase = [&](const QString &secName, quint32 phase) {
                if (!phase) return;
                clampSectionAlignTo(secName, phase & (0U - phase));
            };
            if (hasRodata) {
                const auto s = input.sections.value(".rodata");
                const auto slot = uw.unitSlots.value(".rodata");
                const bool roNeeds8 = sectionNeeds8ByteAlign(input, ".rodata");
                const bool preserveRodataSlot = hasPreservedRodataReloc && s.size != slot.bytes;
                const bool rodataAlignFitsSlot = !roNeeds8 || (slot.vramStart && (slot.vramStart % 8U) == 0U);
                if (rodataAlignFitsSlot && !preserveRodataSlot && slot.bytes && s.size <= slot.bytes &&
                    !retailSectionCollidesLive(".rodata", slot)) {
                    secBase[".rodata"] = slot.vramStart;
                    script += ".rodata " + hex(slot.vramStart) + " : { *(.rodata) }\n";
                } else {
                    const quint32 rawRoPhase = retailSectionPhase(uw.unit, ".rodata");
                    const quint32 roPhase = roNeeds8 ? (rawRoPhase & ~7U) : rawRoPhase;
                    const quint32 roPhasePow2 = roPhase ? (roPhase & (0U - roPhase)) : 16U;
                    if (roPhase)
                        clampSectionAlignForPhase(".rodata", roPhase);
                    else if (roNeeds8)
                        clampSectionAlignTo(".rodata", 8U);
                    bool allowRodataHole = true;
                    for (const auto &sym : std::as_const(input.symbols)) {
                        if (!sym.binding || sym.section != ".rodata" || !sym.size) continue;
                        if (cat.fallback.contains(sym.name)) continue;
                        for (const auto &cUnit : callers.value(sym.name)) {
                            if (cat.units.value(cUnit)["scope"].toString() != id) {
                                allowRodataHole = false;
                                break;
                            }
                        }
                        if (!allowRodataHole) break;
                    }
                    const quint32 reqAlign = roNeeds8
                                                 ? 8U
                                                 : (roPhase ? std::min(std::max(1U, s.align), roPhasePow2)
                                                            : std::max(16U, s.align));
                    const quint32 needed = aligned(s.size, 4);
                    auto holePhasePad = [&](quint32 base) -> quint32 {
                        quint32 a = aligned(base, reqAlign);
                        if (roPhase) a += (roPhase - (a & 15U)) & 15U;
                        return a - base;
                    };
                    int bestHole = -1;
                    quint32 bestSlack = 0xffffffffU;
                    if (allowRodataHole && needed > 0) {
                        for (int hi = 0; hi < holes.size(); ++hi) {
                            const auto &h = holes.at(hi);
                            const quint32 pad = holePhasePad(h.vram);
                            if (pad + needed <= h.free) {
                                const quint32 slack = h.free - (pad + needed);
                                if (bestHole < 0 || slack < bestSlack) {
                                    bestHole = hi;
                                    bestSlack = slack;
                                }
                            }
                        }
                    }
                    if (bestHole >= 0) {
                        auto &h = holes[bestHole];
                        const quint32 pad = holePhasePad(h.vram);
                        const quint32 addr = h.vram + pad;
                        rodataRom = h.rom + pad;
                        rodataInDeadHole = true;
                        h.vram += pad + needed;
                        h.rom += pad + needed;
                        h.free -= pad + needed;
                        secBase[".rodata"] = addr;
                        script += ".rodata " + hex(addr) + " : { *(.rodata) }\n";
                    } else {
                        overflowUsed = true;
                        const quint32 addr = reserveOverflowCode(uw.unit + ":.rodata", s.size, s.align, uw.unit, roPhase);
                        secBase[".rodata"] = addr;
                        rodataInOverflow = true;
                        script += ".rodata " + hex(addr) + " : { *(.rodata) }\n";
                    }
                }
            }
            if (hasData) {
                const auto s = input.sections.value(".data");
                const auto slot = uw.unitSlots.value(".data");
                const bool dataNeeds8 = sectionNeeds8ByteAlign(input, ".data");
                if (hasPreservedDataReloc && s.size != slot.bytes)
                    throw Error("Resized .data with relocation targeting preserved live function in " + uw.unit);
                const bool dataAlignFitsSlot = !dataNeeds8 || (slot.vramStart && (slot.vramStart % 8U) == 0U);
                if (dataAlignFitsSlot && slot.bytes && s.size <= slot.bytes && !retailSectionCollidesLive(".data", slot)) {
                    secBase[".data"] = slot.vramStart;
                    script += ".data " + hex(slot.vramStart) + " : { *(.data) }\n";
                } else {
                    for (const auto &sym : std::as_const(input.symbols)) {
                        if (!sym.binding || sym.section != ".data") continue;
                        checkUnmovableDataOrBss(sym.name, ".data");
                        for (auto ai = unitAliases.begin(); ai != unitAliases.end(); ++ai)
                            if (ai->toObject()["symbol"].toString() == sym.name)
                                checkUnmovableDataOrBss(ai.key(), ".data");
                    }
                    const quint32 rawDataPhase = retailSectionPhase(uw.unit, ".data");
                    const quint32 dataPhase = dataNeeds8 ? (rawDataPhase & ~7U) : rawDataPhase;
                    clampSectionAlignForPhase(".data", dataPhase);
                    overflowUsed = true;
                    const quint32 addr = reserveOverflowCode(uw.unit + ":.data", s.size,
                                                             dataNeeds8 ? std::max(8U, s.align) : s.align,
                                                             uw.unit, dataPhase);
                    secBase[".data"] = addr;
                    dataInOverflow = true;
                    script += ".data " + hex(addr) + " : { *(.data) }\n";
                }
            }
            if (hasBss) {
                const auto s = input.sections.value(".bss");
                if (bssFitsRetail) {
                    secBase[".bss"] = bssStaticBase;
                    script += ".bss " + hex(bssStaticBase) + " (NOLOAD) : { *(.bss) }\n";
                } else {
                    for (const auto &sym : std::as_const(input.symbols)) {
                        if (!sym.binding || (sym.section != ".bss" && sym.section != "COMMON")) continue;
                        checkUnmovableDataOrBss(sym.name, ".bss");
                        for (auto ai = unitAliases.begin(); ai != unitAliases.end(); ++ai)
                            if (ai->toObject()["symbol"].toString() == sym.name)
                                checkUnmovableDataOrBss(ai.key(), ".bss");
                    }
                    const quint32 rawBssPhase = retailSectionPhase(uw.unit, ".bss");
                    const quint32 bssPhase = (s.align >= 8U) ? (rawBssPhase & ~(s.align - 1U)) : rawBssPhase;
                    if (s.align < 8U)
                        clampSectionAlignForPhase(".bss", bssPhase);
                    overflowUsed = true;
                    const quint32 addr = reserveOverflowBss(uw.unit + ":.bss", s.size, s.align, uw.unit, bssPhase);
                    secBase[".bss"] = addr;
                    bssInOverflow = true;
                    script += ".bss " + hex(addr) + " (NOLOAD) : { *(.bss) }\n";
                }
            }
            script += "}\n";
            for (auto i = unitAliases.begin(); i != unitAliases.end(); ++i) {
                const auto a = i->toObject();
                const auto target = a["symbol"].toString();
                if (input.defined.contains(target) && input.refs.contains(i.key()))
                    script += i.key() + " = " + target + " + " + hex(number(a["offset"])) + ";\n";
            }

            Elf linked = linkObjects({input.bytes}, script);
            for (auto i = secBase.cbegin(); i != secBase.cend(); ++i) {
                const auto s = linked.sections.value(i.key());
                if (s.address != *i || s.size != input.sections.value(i.key()).size)
                    throw Error("Overflow section offset drift in " + uw.unit + " " + i.key());
            }
            verifyLinkedSectionAlignments(id, uw.unit, input, linked, secBase, true);
            verifyLinked64BitLoads(id, uw.unit, input, linked, secBase);

            // Verify TryInPlace functions against protected live bytes (including abandoned shrunk tails).
            for (const int fi : uw.funcIndices) {
                auto &f = funcs[fi];
                if (f.state != FuncPlan::State::TryInPlace) continue;
                const auto fnBytes = linked.payload(f.secName);
                const auto retailSlice = retail.mid(qsizetype(f.retailRom), qsizetype(f.newSize));
                const auto liveSlice = liveImage ? liveImage->mid(qsizetype(f.retailRom), qsizetype(f.newSize)) : retailSlice;
                bool changed = false, collides = false;
                for (quint32 off = 0; off + 4U <= f.newSize; off += 4U) {
                    const quint32 w = u32(fnBytes, off);
                    if (w == u32(liveSlice, off)) continue;
                    bool hasSup = false;
                    for (quint32 b = 0; b < 4; ++b)
                        if (isSupersedableByte(qsizetype(f.retailRom + off + b))) hasSup = true;
                    if (w == u32(retailSlice, off) && !hasSup) continue;
                    changed = true;
                    if (f.hasLiveModifiedBody || isProtectedLiveRange(qsizetype(f.retailRom + off), 4)) {
                        collides = true;
                        break;
                    }
                }
                if (!collides && changed && f.newSize < f.retailSize &&
                    isProtectedLiveRange(qsizetype(f.retailRom + f.newSize), f.retailSize - f.newSize))
                    collides = true;
                if (collides) {
                    f.modifiedLiveCollision = true;
                    f.state = FuncPlan::State::PreserveLiveOnly;
                    retryScope = true;
                }
            }

            // If .rodata spilled to overflow or a same-scope dead hole and any global .rodata symbol
            // cannot mirror in retail ROM, publish its moved address immediately so later units in
            // this scope see it, and retry the scope if an earlier edited unit referenced it stale.
            if (!retryScope && (rodataInOverflow || rodataInDeadHole)) {
                const auto roPay = linked.payload(".rodata");
                QMap<QString, quint32> retailSymSizes;
                for (const auto &sv : uw.p["symbols"].toArray()) {
                    const auto so = sv.toObject();
                    if (so["section"].toString() == ".rodata")
                        retailSymSizes.insert(so["name"].toString(), number(so["size"]));
                }
                const quint64 scopeRomVramEnd =
                    quint64(retailScope.start) + quint64(retailScope.romEnd - retailScope.romStart);
                for (const auto &sym : std::as_const(input.symbols)) {
                    if (!sym.binding || sym.section != ".rodata" || !sym.size) continue;
                    const quint32 ovfVram = secBase.value(".rodata") + sym.value;
                    const quint32 rv = cat.fallback.value(sym.name);
                    bool moves = (!rv);
                    if (!moves) {
                        const quint32 origSize = retailSymSizes.value(sym.name, 0U);
                        if (rv < retailScope.start || quint64(rv) + sym.size > scopeRomVramEnd ||
                            origSize == 0U || sym.size > origSize) {
                            moves = true;
                        } else {
                            const quint32 retailRom = retailScope.romStart + (rv - retailScope.start);
                            const auto symBytes = roPay.mid(qsizetype(sym.value), qsizetype(sym.size));
                            for (quint32 b = 0; b < sym.size; ++b) {
                                const qsizetype romPos = qsizetype(retailRom + b);
                                const char liveByte = liveImage ? liveImage->at(romPos) : retail.at(romPos);
                                const char byte = symBytes.at(qsizetype(b));
                                if (byte == liveByte) continue;
                                if (byte == retail.at(romPos) && !isSupersedableByte(romPos)) continue;
                                if (isProtectedLiveByte(romPos)) {
                                    moves = true;
                                    break;
                                }
                            }
                        }
                    }
                    if (!moves) continue;
                    auto publishMovedRodata = [&](const QString &name, quint32 addr) {
                        const bool addrChanged = (combined.value(name) != addr);
                        combined[name] = addr;
                        spilledRodataMoved[name] = addr;
                        scopeMoved[name] = addr;
                        if (addrChanged) {
                            for (int oj = 0; oj < ui; ++oj) {
                                if (refs.value(unitWorks.at(oj).unit).contains(name)) {
                                    retryScope = true;
                                    break;
                                }
                            }
                        }
                    };
                    publishMovedRodata(sym.name, ovfVram);
                    for (auto ai = unitAliases.begin(); ai != unitAliases.end(); ++ai) {
                        const auto a = ai->toObject();
                        if (a["symbol"].toString() != sym.name || input.defined.contains(ai.key())) continue;
                        const quint32 delta = number(a["offset"]);
                        if (delta > sym.size) throw Error("Removed physical entry inside " + sym.name);
                        publishMovedRodata(ai.key(), ovfVram + delta);
                    }
                }
            }

            linkedUnits.append({std::move(workBytes), std::move(input), std::move(linked), std::move(secBase),
                                hasRodata, hasData, hasBss, rodataInOverflow, rodataInDeadHole,
                                dataInOverflow, bssInOverflow, rodataRom});
        }

        if (!retryScope) {
            finalHoles = std::move(holes);
            break;
        }
        if (retry + 1 == maxRetries)
            throw Error("Selective overflow placement did not converge in " + id);
    }

    // Commit phase (runs once after Step 3 converged with zero retries).
    QVector<ShiftableLinkResult::Write> scopeWrites;
    QMap<int, quint32> donorTailStartRom;
    for (const auto &h : std::as_const(finalHoles))
        donorTailStartRom.insert(h.donorIdx, h.rom);
    auto clearSupersedableTail = [&](quint32 fromRom, quint32 toRom) {
        if (fromRom >= toRom) return;
        for (quint32 pos = fromRom; pos < toRom;) {
            const bool needZero = isSupersedableByte(qsizetype(pos)) &&
                                  !isProtectedLiveByte(qsizetype(pos)) &&
                                  (liveImage ? liveImage->at(qsizetype(pos)) : retail.at(qsizetype(pos))) != 0;
            if (!needZero) {
                ++pos;
                continue;
            }
            const quint32 runStart = pos;
            while (pos < toRom && isSupersedableByte(qsizetype(pos)) &&
                   !isProtectedLiveByte(qsizetype(pos)) &&
                   (liveImage ? liveImage->at(qsizetype(pos)) : retail.at(qsizetype(pos))) != 0) {
                ++pos;
            }
            scopeWrites.append({runStart, QByteArray(qsizetype(pos - runStart), 0)});
        }
    };
    auto writeOverflowBlock = [&](const QString &allocKey, quint32 vramAddr, const QByteArray &payload) {
        if (payload.isEmpty()) return;
        const quint32 off = vramAddr - activeOverflowRamBase;
        const auto alloc = overflowCodeAllocs.value(allocKey);
        const quint32 clearLen = std::max(quint32(payload.size()), alloc.second);
        if (quint32(overflowCodePayload.size()) < off + clearLen)
            overflowCodePayload.resize(qsizetype(aligned(off + clearLen, 16)), 0);
        overflowCodePayload.replace(qsizetype(off), qsizetype(clearLen), QByteArray(qsizetype(clearLen), 0));
        overflowCodePayload.replace(qsizetype(off), payload.size(), payload);
    };

    for (int ui = 0; ui < unitWorks.size(); ++ui) {
        const auto &uw = unitWorks.at(ui);
        const auto &lu = linkedUnits.at(ui);
        const auto aliases = uw.p["aliases"].toObject();

        // 1. Commit per-function .text.<fn> sections.
        for (const int fi : uw.funcIndices) {
            const auto &f = funcs.at(fi);
            if (f.state == FuncPlan::State::PreserveLiveOnly) {
                if (f.isGlobal) {
                    bool modified = (f.newSize != f.retailSize);
                    if (!modified && f.newSize == f.retailSize) {
                        const auto linkedPay = lu.linked.payload(f.secName);
                        const auto retailPay = retail.mid(qsizetype(f.retailRom), qsizetype(f.retailSize));
                        if (linkedPay != retailPay) {
                            QSet<quint32> movedRelocOffs;
                            for (const auto &rel : std::as_const(lu.input.relocations)) {
                                if (rel.section != f.secName) continue;
                                bool targetMoved = false;
                                if (rel.target.startsWith(".text.")) {
                                    const QString tFn = rel.target.mid(6);
                                    for (const int sfi : uw.funcIndices) {
                                        if (funcs.at(sfi).name == tFn &&
                                            funcs.at(sfi).placedVram != funcs.at(sfi).retailVram) {
                                            targetMoved = true;
                                            break;
                                        }
                                    }
                                } else if (rel.target == ".rodata") {
                                    targetMoved = lu.rodataInOverflow || lu.rodataInDeadHole;
                                } else if (rel.target == ".data") {
                                    targetMoved = lu.dataInOverflow;
                                } else if (rel.target == ".bss") {
                                    targetMoved = lu.bssInOverflow;
                                } else if (rel.target.isEmpty() && !rel.symbol.isEmpty()) {
                                    targetMoved = combined.contains(rel.symbol) &&
                                                  combined.value(rel.symbol) != cat.fallback.value(rel.symbol);
                                }
                                if (targetMoved) movedRelocOffs.insert(rel.offset);
                            }
                            for (quint32 off = 0; off + 4U <= f.retailSize; off += 4U) {
                                if (u32(linkedPay, off) != u32(retailPay, off) && !movedRelocOffs.contains(off)) {
                                    modified = true;
                                    break;
                                }
                            }
                        }
                    }
                    if (modified) {
                        if (!isUserPatchRange(qsizetype(f.retailRom), f.retailSize)) {
                            throw Error(QString("Wave A edited symbol '%1' in %2 collided with unexpected "
                                                "protected live ROM write at %3..%4 (Zero-Silent-Skip)")
                                            .arg(f.name, f.unit, hex(f.retailRom),
                                                 hex(f.retailRom + f.retailSize)));
                        }
                        if (!out.skippedWaveCSymbols.contains(f.name))
                            out.skippedWaveCSymbols.append(f.name);
                    }
                }
                continue;
            }
            const auto fnBytes = lu.linked.payload(f.secName);
            if (f.state == FuncPlan::State::TryInPlace) {
                const auto retailSlice = retail.mid(qsizetype(f.retailRom), qsizetype(f.newSize));
                const auto liveSlice = liveImage ? liveImage->mid(qsizetype(f.retailRom), qsizetype(f.newSize)) : retailSlice;
                QVector<ShiftableLinkResult::Write> fnWrites;
                auto wordUnchanged = [&](quint32 off) {
                    const quint32 w = u32(fnBytes, off);
                    if (w == u32(liveSlice, off)) return true;
                    if (w != u32(retailSlice, off)) return false;
                    for (quint32 b = 0; b < 4; ++b)
                        if (isSupersedableByte(qsizetype(f.retailRom + off + b)))
                            return false;
                    return true;
                };
                for (quint32 off = 0; off + 4U <= f.newSize;) {
                    if (wordUnchanged(off)) {
                        off += 4U;
                        continue;
                    }
                    const quint32 runStart = off;
                    while (off + 4U <= f.newSize && !wordUnchanged(off))
                        off += 4U;
                    fnWrites.append({f.retailRom + runStart, fnBytes.mid(qsizetype(runStart), qsizetype(off - runStart))});
                }
                scopeWrites += fnWrites;
                if (!f.hasLiveModifiedBody && f.newSize < f.retailSize) {
                    const quint32 tailStart = donorTailStartRom.value(fi, f.retailRom + f.newSize);
                    clearSupersedableTail(tailStart, f.retailRom + f.retailSize);
                }
                LinkedSymbol sym{id, uw.unit, f.name, f.isGlobal ? "GLOBAL" : "LOCAL", ".text", "rx",
                                 f.retailVram, f.retailVram, 0, f.newSize, {}};
                sym.sha256 = composeInPlaceSymbolDigest(retailScope, sym, fnBytes, fnWrites, false);
                out.symbols.append(sym);
                if (f.isGlobal) {
                    for (auto ai = aliases.begin(); ai != aliases.end(); ++ai) {
                        const auto a = ai->toObject();
                        if (a["symbol"] != f.name || lu.input.defined.contains(ai.key())) continue;
                        const auto delta = number(a["offset"]);
                        if (delta > f.newSize) throw Error("Removed physical entry inside " + f.name);
                        LinkedSymbol asym{id, uw.unit, ai.key(), "ALIAS", ".text", "rx",
                                          cat.fallback.value(ai.key()), f.retailVram + delta, 0, f.newSize - delta, {}};
                        asym.sha256 = composeInPlaceSymbolDigest(
                            retailScope, asym, fnBytes.mid(qsizetype(delta)), fnWrites, false);
                        out.symbols.append(asym);
                    }
                }
                for (const auto &rel : std::as_const(lu.input.relocations))
                    if (rel.section == f.secName && rel.offset + 4U <= f.newSize)
                        out.words[f.retailVram + rel.offset] = u32(fnBytes, rel.offset);
            } else if (f.inDeadHole) {
                scopeWrites.append({f.placedRom, fnBytes});
                if (f.hasRetailSlot) {
                    const quint32 jumpWord = 0x08000000U | ((f.placedVram >> 2) & 0x03FFFFFFU);
                    QByteArray tramp(8, 0);
                    put32(tramp, 0, jumpWord);
                    put32(tramp, 4, 0U);
                    scopeWrites.append({f.retailRom, tramp});
                    out.words[f.retailVram] = jumpWord;
                    out.words[f.retailVram + 4U] = 0U;
                    const quint32 tailStart = donorTailStartRom.value(fi, f.retailRom + 8U);
                    clearSupersedableTail(tailStart, f.retailRom + f.retailSize);
                }
                out.symbols.append({id, uw.unit, f.name, f.isGlobal ? "GLOBAL" : "LOCAL", ".text", "rx",
                                    f.hasRetailSlot ? f.retailVram : 0U, f.placedVram, 0, f.newSize, sha256(fnBytes)});
                for (const auto &rel : std::as_const(lu.input.relocations))
                    if (rel.section == f.secName && rel.offset + 4U <= f.newSize)
                        out.words[f.placedVram + rel.offset] = u32(fnBytes, rel.offset);
            } else if (f.inOverflow) {
                writeOverflowBlock(f.unit + ":" + f.secName, f.placedVram, fnBytes);
                if (f.hasRetailSlot) {
                    const quint32 jumpWord = 0x08000000U | ((f.placedVram >> 2) & 0x03FFFFFFU);
                    QByteArray tramp(8, 0);
                    put32(tramp, 0, jumpWord);
                    put32(tramp, 4, 0U);
                    scopeWrites.append({f.retailRom, tramp});
                    out.words[f.retailVram] = jumpWord;
                    out.words[f.retailVram + 4U] = 0U;
                    const quint32 tailStart = donorTailStartRom.value(fi, f.retailRom + 8U);
                    clearSupersedableTail(tailStart, f.retailRom + f.retailSize);
                }
                out.overflowSymbols.append({"overflow:arena", uw.unit, f.name, f.isGlobal ? "GLOBAL" : "LOCAL",
                                            ".text", "rx", f.hasRetailSlot ? f.retailVram : 0U, f.placedVram, 0,
                                            f.newSize, sha256(fnBytes)});
            }
        }

        // 2. Commit .rodata, .data, and .bss sections.
        auto emitRetailDataSection = [&](const QString &secName) {
            const auto slot = uw.unitSlots.value(secName);
            auto block = lu.linked.payload(secName);
            block.resize(qsizetype(slot.bytes), 0);
            const auto retailSlice = retail.mid(qsizetype(slot.romStart), qsizetype(slot.bytes));
            const auto liveSlice = liveImage ? liveImage->mid(qsizetype(slot.romStart), qsizetype(slot.bytes)) : retailSlice;
            QVector<ShiftableLinkResult::Write> secWrites;
            auto byteUnchanged = [&](quint32 off) {
                if (block.at(qsizetype(off)) == liveSlice.at(qsizetype(off))) return true;
                if (block.at(qsizetype(off)) != retailSlice.at(qsizetype(off))) return false;
                return !isSupersedableByte(qsizetype(slot.romStart + off));
            };
            for (quint32 off = 0; off < slot.bytes;) {
                if (byteUnchanged(off)) {
                    ++off;
                    continue;
                }
                const quint32 runStart = off;
                while (off < slot.bytes && !byteUnchanged(off))
                    ++off;
                secWrites.append({slot.romStart + runStart, block.mid(qsizetype(runStart), qsizetype(off - runStart))});
            }
            scopeWrites += secWrites;
            const auto part = lu.linked.sections.value(secName);
            for (const auto &s : std::as_const(lu.input.symbols)) {
                if (s.section != secName || !s.size || s.name.isEmpty()) continue;
                if (!s.binding && s.type != 1 && s.type != 2) continue;
                const quint32 addr = lu.secBase.value(secName) + s.value;
                const quint32 orig = s.binding ? cat.fallback.value(s.name) : addr;
                LinkedSymbol sym{id, uw.unit, s.name, s.binding ? "GLOBAL" : "LOCAL", secName, permission(secName),
                                 orig, addr, 0, s.size, {}};
                const QByteArray symBytes = lu.linked.bytes.mid(qsizetype(part.offset + s.value), qsizetype(s.size));
                sym.sha256 = composeInPlaceSymbolDigest(retailScope, sym, symBytes, secWrites, false);
                out.symbols.append(sym);
            }
            for (const auto &rel : std::as_const(lu.input.relocations)) {
                if (rel.section != secName || rel.offset + 4U > part.size) continue;
                out.words[lu.secBase.value(secName) + rel.offset] = u32(lu.linked.bytes, part.offset + rel.offset);
            }
        };

        if (lu.hasRodata) {
            if (!lu.rodataInOverflow && !lu.rodataInDeadHole) {
                emitRetailDataSection(".rodata");
            } else {
                const auto roPay = lu.linked.payload(".rodata");
                if (lu.rodataInDeadHole) {
                    scopeWrites.append({lu.rodataRom, roPay});
                    for (const auto &rel : std::as_const(lu.input.relocations)) {
                        if (rel.section == ".rodata" && rel.offset + 4U <= quint32(roPay.size()))
                            out.words[lu.secBase.value(".rodata") + rel.offset] = u32(roPay, rel.offset);
                    }
                } else {
                    writeOverflowBlock(uw.unit + ":.rodata", lu.secBase.value(".rodata"), roPay);
                }
                auto recordSpilledRodataSym = [&](const QString &name, const QString &binding,
                                                  quint32 origVram, quint32 placedVram,
                                                  quint32 sz, const QByteArray &digest) {
                    if (lu.rodataInDeadHole) {
                        out.symbols.append({id, uw.unit, name, binding, ".rodata", "r",
                                            origVram, placedVram, 0, sz, digest});
                    } else {
                        out.overflowSymbols.append({"overflow:arena", uw.unit, name, binding, ".rodata", "r",
                                                    origVram, placedVram, 0, sz, digest});
                    }
                };
                QMap<QString, quint32> retailSymSizes;
                for (const auto &sv : uw.p["symbols"].toArray()) {
                    const auto so = sv.toObject();
                    if (so["section"].toString() == ".rodata")
                        retailSymSizes.insert(so["name"].toString(), number(so["size"]));
                }
                for (const auto &sym : std::as_const(lu.input.symbols)) {
                    if (!sym.binding || sym.section != ".rodata" || !sym.size) continue;
                    const quint32 ovfVram = lu.secBase.value(".rodata") + sym.value;
                    const quint32 rv = cat.fallback.value(sym.name);
                    const auto symBytes = roPay.mid(qsizetype(sym.value), qsizetype(sym.size));
                    if (!rv) {
                        scopeMoved[sym.name] = ovfVram;
                        combined[sym.name] = ovfVram;
                        recordSpilledRodataSym(sym.name, "GLOBAL", 0U, ovfVram, sym.size, sha256(symBytes));
                        for (auto ai = aliases.begin(); ai != aliases.end(); ++ai) {
                            const auto a = ai->toObject();
                            if (a["symbol"].toString() != sym.name || lu.input.defined.contains(ai.key())) continue;
                            const quint32 delta = number(a["offset"]);
                            if (delta > sym.size) throw Error("Removed physical entry inside " + sym.name);
                            scopeMoved[ai.key()] = ovfVram + delta;
                            combined[ai.key()] = ovfVram + delta;
                            recordSpilledRodataSym(ai.key(), "ALIAS", cat.fallback.value(ai.key()),
                                                   ovfVram + delta, sym.size - delta,
                                                   sha256(symBytes.mid(qsizetype(delta))));
                        }
                        continue;
                    }
                    const quint64 scopeRomVramEnd =
                        quint64(retailScope.start) + quint64(retailScope.romEnd - retailScope.romStart);
                    const quint32 origSize = retailSymSizes.value(sym.name, 0U);
                    bool collidesMirror = (rv < retailScope.start || quint64(rv) + sym.size > scopeRomVramEnd ||
                                           origSize == 0U || sym.size > origSize);
                    const quint32 retailRom =
                        collidesMirror ? 0U : retailScope.romStart + (rv - retailScope.start);
                    if (!collidesMirror) {
                        for (quint32 b = 0; b < sym.size; ++b) {
                            const qsizetype romPos = qsizetype(retailRom + b);
                            const char liveByte = liveImage ? liveImage->at(romPos) : retail.at(romPos);
                            const char byte = symBytes.at(qsizetype(b));
                            if (byte == liveByte) continue;
                            if (byte == retail.at(romPos) && !isSupersedableByte(romPos)) continue;
                            if (isProtectedLiveByte(romPos)) {
                                collidesMirror = true;
                                break;
                            }
                        }
                    }
                    if (collidesMirror) {
                        auto checkMovableRodata = [&](const QString &name, quint32 origVram, quint32 origSpan) {
                            if (cat.fixed.contains(name))
                                throw Error("Overflow .rodata cannot move early-boot symbol " + name + " in " + uw.unit);
                            if (origVram) {
                                const quint64 symEnd = quint64(origVram) + std::max<quint32>(origSpan, 1U);
                                for (const auto &[pStart, pBytes] : std::as_const(pinnedVrams))
                                    if (pStart < symEnd && quint64(pStart) + pBytes > origVram)
                                        throw Error("Overflow .rodata cannot move pinned symbol " + name + " in " + uw.unit);
                            }
                        };
                        checkMovableRodata(sym.name, rv, origSize);
                        scopeMoved[sym.name] = ovfVram;
                        combined[sym.name] = ovfVram;
                        recordSpilledRodataSym(sym.name, "GLOBAL", rv, ovfVram, sym.size, sha256(symBytes));
                        for (auto ai = aliases.begin(); ai != aliases.end(); ++ai) {
                            const auto a = ai->toObject();
                            if (a["symbol"].toString() != sym.name || lu.input.defined.contains(ai.key())) continue;
                            const quint32 delta = number(a["offset"]);
                            if (delta > sym.size) throw Error("Removed physical entry inside " + sym.name);
                            const quint32 aliasRv = cat.fallback.value(ai.key());
                            const quint32 aliasOrigSpan = (origSize > delta) ? (origSize - delta) : 1U;
                            checkMovableRodata(ai.key(), aliasRv, aliasOrigSpan);
                            scopeMoved[ai.key()] = ovfVram + delta;
                            combined[ai.key()] = ovfVram + delta;
                            recordSpilledRodataSym(ai.key(), "ALIAS", aliasRv, ovfVram + delta,
                                                   sym.size - delta,
                                                   sha256(symBytes.mid(qsizetype(delta))));
                        }
                        continue;
                    }
                    auto mirrorUnchanged = [&](quint32 b) {
                        const qsizetype romPos = qsizetype(retailRom + b);
                        const char liveByte = liveImage ? liveImage->at(romPos) : retail.at(romPos);
                        const char byte = symBytes.at(qsizetype(b));
                        if (byte == liveByte) return true;
                        if (byte != retail.at(romPos)) return false;
                        return !isSupersedableByte(romPos);
                    };
                    for (quint32 b = 0; b < sym.size;) {
                        if (mirrorUnchanged(b)) {
                            ++b;
                            continue;
                        }
                        const quint32 runStart = b;
                        while (b < sym.size && !mirrorUnchanged(b))
                            ++b;
                        scopeWrites.append({retailRom + runStart, symBytes.mid(qsizetype(runStart), qsizetype(b - runStart))});
                    }
                }
            }
        }
        if (lu.hasData) {
            if (!lu.dataInOverflow) {
                emitRetailDataSection(".data");
            } else {
                const auto daPay = lu.linked.payload(".data");
                writeOverflowBlock(uw.unit + ":.data", lu.secBase.value(".data"), daPay);
                for (const auto &sym : std::as_const(lu.input.symbols)) {
                    if (sym.section != ".data" || !sym.size || sym.name.isEmpty()) continue;
                    if (!sym.binding && sym.type != 1 && sym.type != 2) continue;
                    const quint32 ovfVram = lu.secBase.value(".data") + sym.value;
                    out.overflowSymbols.append({"overflow:arena", uw.unit, sym.name,
                                                sym.binding ? "GLOBAL" : "LOCAL", ".data", "rw",
                                                sym.binding ? cat.fallback.value(sym.name) : 0U, ovfVram, 0,
                                                sym.size, sha256(daPay.mid(qsizetype(sym.value), qsizetype(sym.size)))});
                }
            }
        }
        if (lu.hasBss) {
            const quint32 bssBase = lu.secBase.value(".bss");
            for (const auto &sym : std::as_const(lu.input.symbols)) {
                if (sym.section != ".bss" || !sym.size || sym.name.isEmpty()) continue;
                if (!sym.binding && sym.type != 1 && sym.type != 2) continue;
                const quint32 addr = bssBase + sym.value;
                const quint32 orig = sym.binding ? cat.fallback.value(sym.name) : addr;
                if (lu.bssInOverflow) {
                    out.overflowSymbols.append({"overflow:arena", uw.unit, sym.name,
                                                sym.binding ? "GLOBAL" : "LOCAL", ".bss", "rw",
                                                orig, addr, 0, sym.size, {}});
                } else {
                    out.symbols.append({id, uw.unit, sym.name, sym.binding ? "GLOBAL" : "LOCAL",
                                        ".bss", "rw", orig, addr, 0, sym.size, {}});
                }
            }
        }
        for (const auto &nc : uw.newCommons) {
            const quint32 addr = u32(lu.workBytes, nc.symAt + 4);
            out.overflowSymbols.append({"overflow:arena", uw.unit, nc.name, "COMMON", ".bss", "rw",
                                        0U, addr, 0, nc.size, {}});
        }
    }

    // Hard disjointness invariant across all writes emitted for scope S.
    if (scopeWrites.size() > 1) {
        auto sortedWrites = scopeWrites;
        std::sort(sortedWrites.begin(), sortedWrites.end(),
                  [](const ShiftableLinkResult::Write &a, const ShiftableLinkResult::Write &b) {
                      return a.offset < b.offset;
                  });
        for (qsizetype i = 1; i < sortedWrites.size(); ++i) {
            const quint64 prevEnd = quint64(sortedWrites[i - 1].offset) + quint64(sortedWrites[i - 1].bytes.size());
            if (prevEnd > sortedWrites[i].offset) {
                throw Error(QString("Overlapping selective overflow writes in %1 at %2 and %3")
                                .arg(id, hex(sortedWrites[i - 1].offset), hex(sortedWrites[i].offset)));
            }
        }
    }

    out.writes += scopeWrites;
    for (auto mi = scopeMoved.cbegin(); mi != scopeMoved.cend(); ++mi)
        out.moved[mi.key()] = mi.value();

    // Rebind unedited callers in scope S referencing movedExternal OR newly moved intra-scope symbols.
    Addresses rebindMoved = movedExternal;
    for (auto mi = out.moved.cbegin(); mi != out.moved.cend(); ++mi)
        rebindMoved[mi.key()] = mi.value();
    QStringList callersToBuild;
    for (const auto &unit : std::as_const(scopeUnits)) {
        if (edits.contains(unit)) continue;
        for (const auto &ref : refs.value(unit)) {
            if (rebindMoved.contains(ref)) {
                callersToBuild << unit;
                break;
            }
        }
    }
    prepare(callersToBuild, true);
    rebindBatch(out, callersToBuild, rebindMoved, waveC);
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
            const quint32 phase = retailSectionPhase(unit, name);
            const quint32 phasePow2 = phase ? (phase & (0U - phase)) : 16U;
            if (!edited && (!hasAux || name == ".data") && !sl.isEmpty()) {
                const quint32 retailBytes = number(sl["bytes"]);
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
            } else if (hasAux && name == ".rodata" && !edited) {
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
                used = aligned(used, std::min(s.align, 8U));
                if (used > 0 && used < s.size && e.payload(name).mid(used) == QByteArray(s.size - used, 0))
                    put32(bytes, s.header + 20, used);
            }
            const bool needs8 = edited && sectionNeeds8ByteAlign(e, name);
            const quint32 ldAlign = needs8 ? std::max(8U, std::min(s.align, phasePow2))
                                           : std::min(s.align, phasePow2);
            if (s.align > ldAlign)
                put32(bytes, s.header + 32, ldAlign);
        }
        if (const auto bss = e.sections.value(".bss"); bss.size) {
            const auto contract = cat.units.value(unit)["bssContract"].toObject();
            const quint32 staticBytes = number(contract["staticBytes"]);
            // Trim trailing KMC 16-byte .bss zero padding on BOTH edited and unedited units
            // whenever every .bss symbol fits within staticBytes, so un-grown edited TUs stay
            // inside their exact retail static slot in the monolithic .bss frame.
            if (staticBytes > 0 && staticBytes < bss.size) {
                bool safe = true;
                for (const auto &sym : std::as_const(e.symbols))
                    if (sym.section == ".bss" && (sym.value >= staticBytes || sym.value + sym.size > staticBytes))
                        safe = false;
                if (safe) put32(bytes, bss.header + 20, staticBytes);
            }
            const bool bssNeeds8 = edited && sectionNeeds8ByteAlign(e, ".bss");
            const quint32 phase = retailSectionPhase(unit, ".bss");
            const quint32 phasePow2 = phase ? (phase & (0U - phase)) : 16U;
            const quint32 ldAlign = bssNeeds8 ? std::max(8U, std::min(bss.align, phasePow2))
                                              : std::min(bss.align, phasePow2);
            if (bss.align > ldAlign)
                put32(bytes, bss.header + 32, ldAlign);
        }
        return bytes;
    };
    Addresses rebindMap;
    for (const auto &sym : std::as_const(rebindSymbolOverrides)) {
        if (!sym.coexistWithScope.isEmpty() && !cat.coexist(s.id, sym.coexistWithScope))
            continue;
        rebindMap[sym.name] = sym.vram;
    }
    const auto retailScope = cat.retail.value(s.id);
    const quint32 retailBssStart = retailScope.bssStart;
    const quint32 retailBssEnd = retailScope.bssEnd;
    const quint32 retailBssBytes = retailBssEnd > retailBssStart ? (retailBssEnd - retailBssStart) : 0U;
    const bool useMonolithicBss = retailBssBytes > 0U;

    struct MonolithicBssExport {
        QString name, unit, binding;
        quint32 rv = 0, size = 0;
    };
    QVector<MonolithicBssExport> monolithicBssExports;
    QSet<QString> monolithicBssNames;

    // Convert un-grown retail COMMON symbols into SHN_UNDEF so GNU ld resolves them directly
    // to their exact retail relative offset inside the monolithic [retailBssStart..retailBssEnd)
    // .bss frame (preventing interior-array COMMON symbols like ovl_07 D_801F0D54 from splitting
    // unowned arrays or detaching to the end of .bss).
    auto bindMonolithicCommons = [&](QByteArray bytes, const QString &unit) {
        if (!useMonolithicBss) return bytes;
        const auto p = cat.units.value(unit);
        QMap<QString, QJsonObject> commonSpecs;
        for (const auto &v : p["bssContract"].toObject()["commonSymbols"].toArray()) {
            const auto o = v.toObject();
            commonSpecs.insert(o["symbol"].toString(), o);
        }
        if (commonSpecs.isEmpty()) return bytes;
        const Elf e(bytes);
        const auto aliases = p["aliases"].toObject();
        for (const auto &sym : std::as_const(e.symbols)) {
            if (sym.section != "COMMON" || !sym.binding) continue;
            if (rebindMap.contains(sym.name) || !commonSpecs.contains(sym.name)) continue;
            const auto spec = commonSpecs.value(sym.name);
            const quint32 rv = number(spec["vram"]);
            const quint32 specBytes = number(spec["bytes"]);
            if (sym.size > specBytes || rv < retailBssStart ||
                quint64(rv) + specBytes > quint64(retailBssEnd))
                continue;
            // Convert SHN_COMMON -> SHN_UNDEF so GNU ld resolves against the monolithic script symbol.
            put32(bytes, sym.at + 4, 0U);
            put32(bytes, sym.at + 8, 0U);
            put16(bytes, sym.at + 14, 0U);
            if (!monolithicBssNames.contains(sym.name)) {
                monolithicBssNames.insert(sym.name);
                monolithicBssExports.append({sym.name, unit, QStringLiteral("COMMON"), rv, sym.size});
                for (auto ai = aliases.begin(); ai != aliases.end(); ++ai) {
                    const auto a = ai->toObject();
                    if (a["symbol"].toString() != sym.name || e.defined.contains(ai.key()) ||
                        monolithicBssNames.contains(ai.key()))
                        continue;
                    const quint32 delta = number(a["offset"]);
                    if (delta <= sym.size && rv + delta < retailBssEnd) {
                        monolithicBssNames.insert(ai.key());
                        monolithicBssExports.append(
                            {ai.key(), unit, QStringLiteral("ALIAS"), rv + delta, sym.size - delta});
                    }
                }
            }
        }
        return bytes;
    };

    QSet<QString> renamedGlobals;
    auto renameReboundGlobals = [&](QByteArray bytes) {
        if (rebindMap.isEmpty()) return bytes;
        const Elf e(bytes);
        QVector<QPair<quint32, QByteArray>> toRename;
        for (const auto &sym : std::as_const(e.symbols)) {
            if (!sym.binding || sym.section.isEmpty() || sym.section == "ABS") continue;
            if (!rebindMap.contains(sym.name)) continue;
            toRename.append({sym.at, QByteArray("__lc_retail_") + sym.name.toLatin1()});
            renamedGlobals.insert(sym.name);
        }
        if (toRename.isEmpty()) return bytes;
        const auto strSec = e.sections.value(".strtab");
        if (!strSec.header || !strSec.size) return bytes;
        QByteArray newStr = bytes.mid(qsizetype(strSec.offset), qsizetype(strSec.size));
        for (const auto &[symAt, renamed] : std::as_const(toRename)) {
            const quint32 nameOff = quint32(newStr.size());
            newStr.append(renamed);
            newStr.append('\0');
            put32(bytes, qsizetype(symAt), nameOff);
        }
        while (bytes.size() % 4) bytes.append('\0');
        const quint32 newStrOffset = quint32(bytes.size());
        bytes.append(newStr);
        put32(bytes, qsizetype(strSec.header + 16), newStrOffset);
        put32(bytes, qsizetype(strSec.header + 20), quint32(newStr.size()));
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
    for (const auto &unit : std::as_const(units))
        append(renameReboundGlobals(bindMonolithicCommons(compactForFullLink(raw.value(unit), unit), unit)));
    QSet<QString> definedOrRebound = defined;
    definedOrRebound.unite(renamedGlobals);
    definedOrRebound.unite(monolithicBssNames);
    const auto storage = retained(s.id, definedOrRebound, !useMonolithicBss);
    if (!storage.isEmpty()) {
        append(storage);
        units << "retained:" + s.id;
    }

    if (useMonolithicBss) {
        const auto meta = cat.metadata.value(s.id);
        Addresses bssCandidates;
        for (const auto &name : cat.fixed)
            if (!definedOrRebound.contains(name) && !cat.boundaries.contains(name))
                bssCandidates[name] = cat.fallback.value(name);
        for (auto it = callers.cbegin(); it != callers.cend(); ++it) {
            if (definedOrRebound.contains(it.key()) || cat.boundaries.contains(it.key())) continue;
            for (const auto &caller : it.value()) {
                if (cat.coexist(s.id, cat.units.value(caller)["scope"].toString())) {
                    bssCandidates.insert(it.key(), cat.fallback.value(it.key()));
                    break;
                }
            }
        }
        for (const auto &v : meta["unownedBss"].toArray()) {
            const auto r = v.toObject();
            const quint32 begin = number(r["vramStart"]), size = number(r["bytes"]);
            for (auto it = bssCandidates.cbegin(); it != bssCandidates.cend(); ++it) {
                const quint32 rv = it.value();
                if (rv >= begin && rv < begin + size && !monolithicBssNames.contains(it.key())) {
                    monolithicBssNames.insert(it.key());
                    monolithicBssExports.append({it.key(), "retained:" + s.id, QStringLiteral("GLOBAL"), rv, 0U});
                }
            }
        }
        std::sort(monolithicBssExports.begin(), monolithicBssExports.end(),
                  [](const MonolithicBssExport &a, const MonolithicBssExport &b) {
                      return a.rv != b.rv ? a.rv < b.rv : a.name < b.name;
                  });
        defined.unite(monolithicBssNames);
    }
    undefined.subtract(defined);

    QVector<QMap<QString, quint32>> inputPhases(inputs.size());
    QMap<QString, QVector<int>> sectionOrder;
    auto buildPhaseSectionBody = [&](const QString &secName, const QString &tail) {
        QVector<int> pending;
        for (int i = 0; i < inputs.size(); ++i) {
            const auto part = inputs.at(i).sections.value(secName);
            if (!part.size) continue;
            quint32 ph = retailSectionPhase(units.at(i), secName);
            if (edits.contains(units.at(i)) && sectionNeeds8ByteAlign(inputs.at(i), secName))
                ph &= ~7U;
            inputPhases[i][secName] = ph;
            pending.append(i);
        }
        QVector<int> orderedIdx;
        orderedIdx.reserve(pending.size());
        quint32 dot = 0;
        while (!pending.isEmpty()) {
            int bestPos = 0;
            quint32 bestPad = (inputPhases.at(pending.at(0)).value(secName) - (dot & 15U)) & 15U;
            for (int p = 1; p < pending.size(); ++p) {
                const int idx = pending.at(p);
                const quint32 candPad = (inputPhases.at(idx).value(secName) - (dot & 15U)) & 15U;
                if (candPad < bestPad) {
                    bestPad = candPad;
                    bestPos = p;
                }
            }
            const int chosen = pending.takeAt(bestPos);
            orderedIdx.append(chosen);
            const auto part = inputs.at(chosen).sections.value(secName);
            dot = aligned(dot + bestPad, part.align) + part.size;
        }
        sectionOrder.insert(secName, orderedIdx);
        QString body;
        for (const int i : orderedIdx) {
            const quint32 phase = inputPhases.at(i).value(secName, 0U);
            body += QString("  . = . + ((%1 - (. & 15)) & 15);\n  u%2.o(%3)\n")
                        .arg(phase)
                        .arg(i)
                        .arg(secName);
        }
        if (orderedIdx.isEmpty()) body = " *(" + secName + ") ";
        if (!tail.isEmpty()) body += " " + tail + " ";
        return body;
    };

    QVector<QPair<quint32, int>> monolithicBssUnits;
    QVector<int> appendedBssUnits;
    QString bssBody;
    const quint32 bssFramePhase = retailBssStart & 15U;
    if (useMonolithicBss) {
        for (int i = 0; i < inputs.size(); ++i) {
            const auto part = inputs.at(i).sections.value(".bss");
            if (!part.size) continue;
            const QString &uName = units.at(i);
            const auto contract = cat.units.value(uName)["bssContract"].toObject();
            const quint32 staticBase = contract["staticBaseNumber"].isDouble() ? number(contract["staticBaseNumber"]) : 0U;
            const quint32 staticBytes = contract["staticBytes"].isDouble() ? number(contract["staticBytes"]) : 0U;
            const bool bssNeeds8 = edits.contains(uName) && sectionNeeds8ByteAlign(inputs.at(i), ".bss");
            const bool alignOk = !bssNeeds8 || (staticBase % 8U) == 0U;
            if (!uName.startsWith("retained:") && staticBase >= retailBssStart &&
                part.size <= staticBytes && quint64(staticBase) + part.size <= quint64(retailBssEnd) &&
                alignOk) {
                monolithicBssUnits.append({staticBase - retailBssStart, i});
            } else {
                quint32 ph = retailSectionPhase(uName, ".bss");
                if (bssNeeds8)
                    ph &= ~7U;
                inputPhases[i][".bss"] = ph;
                appendedBssUnits.append(i);
            }
        }
        std::sort(monolithicBssUnits.begin(), monolithicBssUnits.end(),
                  [](const QPair<quint32, int> &a, const QPair<quint32, int> &b) {
                      return a.first != b.first ? a.first < b.first : a.second < b.second;
                  });
        bssBody += QString("  . = . + ((%1 - (. & 15)) & 15);\n  __lc_bss_base = .;\n").arg(bssFramePhase);
        quint32 prevEnd = 0U;
        for (const auto &[off, idx] : std::as_const(monolithicBssUnits)) {
            if (off < prevEnd)
                throw Error(QString("Overlapping retail static .bss in %1 at %2").arg(s.id, hex(retailBssStart + off)));
            if (off > prevEnd)
                bssBody += QString("  . = . + %1;\n").arg(hex(off - prevEnd));
            bssBody += QString("  u%1.o(.bss)\n").arg(idx);
            prevEnd = off + inputs.at(idx).sections.value(".bss").size;
        }
        if (prevEnd < retailBssBytes) {
            // Ensure GNU ld / in-process linker emits a real SHT_NOBITS .bss section spanning
            // the full retail [retailBssStart..retailBssEnd) frame even when retail .bss holds
            // only unowned slices or COMMON symbols (e.g. ovl_00, ovl_08).
            const int padIdx = int(objects.size());
            if (qEnvironmentVariableIntValue("LORDLY_DISABLE_INPROCESS_LINKER") == 0) {
                objects.append(synthesizeBssSpacerElf(retailBssBytes - prevEnd));
            } else {
                const QString padDir = nextWorkSubdir();
                const QString padAsm = QString(".section .bss,\"aw\",@nobits\n.balign 1\n.space %1\n")
                                           .arg(retailBssBytes - prevEnd);
                writeTempFile(padDir + "/source.s", padAsm.toLatin1());
                compiler.run("mips-kmc-elf-as.exe",
                             {"-G", "0", "-mips3", "-mabi=32", "-force-n64align", "-EB",
                              "-o", "source.o", "source.s"},
                             padDir);
                objects.append(strip(padDir));
            }
            bssBody += QString("  u%1.o(.bss)\n").arg(padIdx);
        }
        for (const int idx : std::as_const(appendedBssUnits)) {
            const quint32 phase = inputPhases.at(idx).value(".bss", 0U);
            bssBody += QString("  . = . + ((%1 - (. & 15)) & 15);\n  u%2.o(.bss)\n").arg(phase).arg(idx);
        }
        bssBody += "  *(.sbss) *(.scommon) *(COMMON)\n";
    } else {
        bssBody = buildPhaseSectionBody(".bss", "*(.sbss) *(.scommon) *(COMMON)");
    }

    QString textBody;
    QVector<int> textOrder;
    for (int i = 0; i < inputs.size(); ++i) {
        if (inputs.at(i).sections.value(".text").size) {
            textOrder.append(i);
            textBody += QString("  u%1.o(.text)\n").arg(i);
        }
    }
    sectionOrder.insert(".text", textOrder);
    if (textBody.isEmpty()) textBody = " *(.text) ";

    QString script = "OUTPUT_ARCH(mips)\nSECTIONS {\n.text " + hex(s.start) + " : {\n" + textBody + "}\n"
        ". = ALIGN(16);\n.rodata : {\n" + buildPhaseSectionBody(".rodata", {}) + "}\n"
        ". = ALIGN(16);\n.data : {\n" + buildPhaseSectionBody(".data", {}) + "}\n"
        ". = ALIGN(16);\n.bss (NOLOAD) : {\n" + bssBody + "}\n}\n";
    if (useMonolithicBss) {
        for (const auto &exp : std::as_const(monolithicBssExports))
            script += exp.name + " = __lc_bss_base + " + hex(exp.rv - retailBssStart) + ";\n";
    }
    for (const auto &unit : std::as_const(units)) {
        const auto aliases = cat.units.value(unit)["aliases"].toObject();
        for (auto i = aliases.begin(); i != aliases.end(); ++i) {
            const auto a = i->toObject();
            const auto target = a["symbol"].toString();
            if (!external.contains(i.key()) && !monolithicBssNames.contains(i.key()) &&
                (defined.contains(target) || rebindMap.contains(target)) &&
                undefined.remove(i.key())) {
                if (rebindMap.contains(target))
                    script += i.key() + " = " + hex(rebindMap.value(target) + number(a["offset"])) + ";\n";
                else
                    script += i.key() + " = " + target + " + " + hex(number(a["offset"])) + ";\n";
            }
        }
    }
    const auto linked = linkObjects(objects, script + assignments(out, undefined, external));
    s.mode = "full-relink";
    s.textStart = s.start;
    quint32 cursor = s.start;
    QVector<Addresses> bases(inputs.size());
    quint32 bssFrameBase = 0U;
    for (const QString &name : {QString(".text"), QString(".rodata"), QString(".data"), QString(".bss")}) {
        const auto section = linked.sections.value(name);
        if (section.size && (section.address != aligned(cursor, std::max(16U,section.align)) ||
                             quint64(section.address) + section.size > 0x80400000ULL))
            throw Error("Unexpected full-link section address in " + s.id + name);
        if (name == ".bss" && useMonolithicBss) {
            bssFrameBase = section.address + ((bssFramePhase - (section.address & 15U)) & 15U);
            for (const auto &[off, idx] : std::as_const(monolithicBssUnits))
                bases[idx][".bss"] = bssFrameBase + off;
            quint32 address = bssFrameBase + retailBssBytes;
            for (const int idx : std::as_const(appendedBssUnits)) {
                const auto part = inputs.at(idx).sections.value(".bss");
                const quint32 phase = inputPhases.at(idx).value(".bss", 0U);
                address += (phase - (address & 15U)) & 15U;
                address = aligned(address, part.align);
                bases[idx][".bss"] = address;
                address += part.size;
            }
            if (address > section.address + section.size) throw Error("Incomplete linked section .bss");
        } else {
            quint32 address = section.address;
            for (const int i : sectionOrder.value(name)) {
                const auto part = inputs.at(i).sections.value(name);
                if (!part.size) continue;
                if (name != ".text") {
                    const quint32 phase = inputPhases.at(i).value(name, 0U);
                    address += (phase - (address & 15U)) & 15U;
                }
                address = aligned(address, part.align);
                bases[i][name] = address;
                address += part.size;
            }
            if (address > section.address + section.size) throw Error("Incomplete linked section " + name);
        }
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
    for (int i = 0; i < inputs.size(); ++i) {
        verifyLinkedSectionAlignments(s.id, units.at(i), inputs.at(i), linked, bases.at(i),
                                      edits.contains(units.at(i)));
        verifyLinked64BitLoads(s.id, units.at(i), inputs.at(i), linked, bases.at(i));
        collect(out, inputs.at(i), linked, units.at(i), bases.at(i));
    }
    if (useMonolithicBss) {
        for (const auto &exp : std::as_const(monolithicBssExports)) {
            const quint32 addr = bssFrameBase + (exp.rv - retailBssStart);
            if (addr != exp.rv) out.moved[exp.name] = addr;
            out.symbols.append({s.id, exp.unit, exp.name, exp.binding, QStringLiteral(".bss"),
                                QStringLiteral("rw"), exp.rv, addr, 0, exp.size, {}});
        }
    }
    const auto boundaries = cat.metadata.value(s.id)["boundaries"].toObject();
    for (auto i = boundaries.begin(); i != boundaries.end(); ++i) {
        const auto kind = i->toObject()["kind"].toString();
        const auto value = kind.endsWith("text_start") ? s.start : kind.endsWith("data_start") ? s.dataStart :
                           kind.endsWith("bss_start") ? s.bssStart : s.bssEnd;
        if (value != cat.fallback.value(i.key())) out.moved[i.key()] = value;
    }
}
} // namespace lordly::shift
