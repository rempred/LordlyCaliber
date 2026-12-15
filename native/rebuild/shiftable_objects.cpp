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
    for (const auto &v : p["headers"].toArray()) {
        const auto h = v.toObject();
        const auto path = h["path"].toString();
        headers[path] = libraryFile(path, h["sha256"]);
    }
    const QJsonObject recipe{{"mode",caller ? "projected-v1" : "raw-v1"},{"profile",p["compilerProfile"]},
        {"fingerprint",QString::fromLatin1(cat.fingerprint)},{"headers",p["headers"]},
        {"cc1",plan["cc1"]},{"assembler",plan["assemble"]},{"cpp","-P -undef -nostdinc mips3 big-endian v1"},
        {"projection",caller ? plan["objectSha256"] : QJsonValue()}};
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
    pool.setMaxThreadCount(std::clamp(pool.maxThreadCount(), 1, 12));
    QtConcurrent::blockingMap(&pool, jobs, [&](Job &job) {
        try { job.bytes = compile(job.unit, caller); }
        catch (...) { job.error = std::current_exception(); }
    });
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

void Build::collect(Output &out, const Elf &input, const Elf &linked, const QString &unit, const Addresses &base) {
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
        out.symbols.append({out.scope.id, unit, name, binding, section, permission(section), original, address, 0, size, digest});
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
            const auto start = s.section == ".bss" ? producer["bssContract"].toObject()["staticBaseNumber"] :
                                                     slot["vramStart"];
            for (const auto &v : producer["symbols"].toArray()) {
                const auto sym = v.toObject();
                if (start.isDouble() && sym["name"] == s.name && sym["section"] == s.section)
                    original = number(start) + number(sym["offset"]);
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
void Build::rebind(Output &out, const QString &unit, const Addresses &external) {
    const auto p = cat.units.value(unit), plan = p["projectedCaller"].toObject();
    auto bytes = projected.value(unit);
    const Elf input(bytes, false, true);
    projectTuObject(bytes, plan);
    const auto script = plan["script"].toString();
    const auto split = script.indexOf("SECTIONS {");
    if (split < 0) throw Error("Missing projected placement script");
    const auto linked = linkObjects({bytes}, assignments(out, input.refs, external, p["bindings"].toObject()) + script.mid(split));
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
    QMap<QString, QSet<quint32>> permitted;
    for (const auto &r : input.relocations) {
        if (!r.target.isEmpty() || !external.contains(r.symbol)) continue;
        QString name = r.section;
        if (name == plan["text"].toString()) name = ".text";
        else if (name.endsWith(".data")) name = ".data";
        else if (name.endsWith(".rodata")) name = ".rodata";
        permitted[name].insert(r.offset);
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
            if (i % 4 == 0 && i + 4 <= size && permitted[name].remove(offset + i)) {
                const auto word = u32(block, i);
                out.words[number(part["address"]) + i] = word;
                if (word != u32(retail, pos + i)) out.writes.append({pos + i, block.mid(i, 4)});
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

bool Build::tryLinkScopeInPlace(Output &out, const Addresses &external) {
    const auto id = out.scope.id;
    if (forced.contains(id) || out.scope.start != cat.retail.value(id).start) return false;
    QStringList callersToBuild;
    for (const auto &unit : cat.byScope.value(id)) {
        if (!edits.contains(unit)) {
            for (const auto &ref : refs.value(unit)) if (external.contains(ref)) {
                callersToBuild << unit;
                break;
            }
            continue;
        }
        const auto p = cat.units.value(unit);
        Elf input(raw.value(unit));
        if (!input.fit(p)) return false;
        Addresses base;
        QString script = assignments(out, input.refs, external, p["bindings"].toObject()) + "SECTIONS {\n";
        for (const auto &s : std::as_const(input.sections)) {
            if (!(s.flags & 2) || !s.size) continue;
            const bool bss = s.name == ".bss";
            const auto address = number(bss ? p["bssContract"].toObject()["staticBaseNumber"] :
                                        p["slots"].toObject()[s.name].toObject()["vramStart"]);
            base[s.name] = address;
            script += s.name + " " + hex(address) + (bss ? " (NOLOAD)" : "") + " : { *(" + s.name + ") }\n";
        }
        const auto linked = linkObjects({input.bytes}, script + "}\n");
        for (auto i = base.cbegin(); i != base.cend(); ++i) {
            const auto s = linked.sections.value(i.key());
            if (s.address != *i || s.size != input.sections.value(i.key()).size)
                throw Error("In-place section offset drift in " + unit + i.key());
            if (i.key() == ".bss") continue;
            const auto slot = p["slots"].toObject()[i.key()].toObject();
            auto block = linked.payload(i.key());
            block.resize(number(slot["bytes"]), 0);
            out.writes.append({number(slot["romStart"]), block});
        }
        collect(out, input, linked, unit, base);
    }
    prepare(callersToBuild, true);
    for (const auto &unit : callersToBuild) rebind(out, unit, external);
    out.scope.mode = "in-place";
    return true;
}

void Build::linkModScope(Output &out, const Addresses &external) {
    auto &s = out.scope;
    auto units = cat.byScope.value(s.id);
    prepare(units, false);
    QSet<QString> defined, undefined;
    QVector<Elf> inputs;
    QVector<QByteArray> objects;
    auto append = [&](const QByteArray &bytes) {
        const Elf input(bytes);
        if (defined.intersects(input.defined)) throw Error("Duplicate global definition in " + s.id);
        defined.unite(input.defined);
        undefined.unite(input.refs);
        inputs.append(input);
        objects.append(input.bytes);
    };
    for (const auto &unit : std::as_const(units)) append(raw.value(unit));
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
