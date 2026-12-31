#include "rebuild/tu_patch_compiler.h"
#include "engine/project.h"
#include "engine/rom.h"
#include "engine/user_extension.h"
#include "rebuild/accepted_rom.h"
#include "rebuild/compiler.h"
#include "rebuild/elf_linker.h"
#include <QByteArray>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QVariant>
#include <QtTypes>
#include <variant>

namespace lordly {
namespace {
// Use the same embedded manifest as the authenticated ROM build. Stage its
// shared headers once, including transitive includes outside the selected TU.
struct PatchLibrary {
    QJsonArray sources;
    QTemporaryDir headers;
    QByteArray catalogSha256;

    PatchLibrary() {
        const auto catalog = readBuildFile(":/game/accepted/rom-owners.json");
        catalogSha256 = sha256(catalog);
        sources = QJsonDocument::fromJson(catalog).object()["sources"].toArray();
        if (sources.isEmpty() || !headers.isValid())
            throw Error("Cannot prepare the accepted C patch library");
        QSet<QString> staged;
        for (const auto &source : sources) {
            for (const auto &value : source.toObject()["headers"].toArray()) {
                const auto header = value.toObject();
                const auto path = header["path"].toString();
                if (!path.startsWith("include/") || staged.contains(path))
                    continue;
                const auto bytes = readBuildFile(":/game/accepted/library/" + path);
                if (sha256(bytes) != header["sha256"].toString().toLower().toLatin1())
                    throw Error("Changed accepted header: " + path);
                const auto file = headers.filePath(path);
                if (!QDir().mkpath(QFileInfo(file).absolutePath()))
                    throw Error("Cannot stage accepted header: " + path);
                writeTempFile(file, bytes);
                staged.insert(path);
            }
        }
    }
};

const PatchLibrary &patchLibrary() {
    static const PatchLibrary library;
    return library;
}

VerifiedTuMember verifiedMember(const QJsonObject &tu, const QString &symbol, bool importStorage) {
    const auto targets = tu["targetRanges"].toObject();
    const auto first = targets[symbol].toArray().first().toObject();
    VerifiedTuMember member{{}, symbol, quint32(first["address"].toInteger())};
    member.start = quint32(first["start"].toInteger());
    QByteArray retail;
    // A single member can have several consecutive physical proofs. Exclude
    // auxiliary tables and verify each code part against the linked baseline.
    for (const auto &row : tu["parts"].toArray()) {
        const auto part = row.toObject();
        if (part["symbol"] != symbol)
            continue;
        if (!part["code"].toInt()) {
            auto table = part;
            table["offset"] = 0;
            table["sha256"] = part["sha256"].toString().toLower();
            member.tables.append(table);
            continue;
        }
        const int offset = part["start"].toInt(), size = part["size"].toInt();
        const auto bytes = acceptedRomBytes(offset, size);
        if (offset != first["start"].toInteger() + member.size ||
            part["address"].toInteger() != qint64(member.address) + member.size || size <= 0 ||
            (size & 3) || sha256(bytes) != part["sha256"].toString().toLower().toLatin1())
            throw Error("Unverified retail member: " + symbol);
        retail += bytes;
        member.size += size;
    }
    if (!member.size)
        throw Error("No retail code for " + symbol);

    const auto imports = tu["bindings"].toObject();
    for (auto i = imports.begin(); i != imports.end(); ++i)
        member.bindings.insert(i.key(), quint32(i->toInteger()));
    for (auto i = targets.begin(); i != targets.end(); ++i)
        member.bindings.insert(i.key(),
                               quint32(i->toArray().first().toObject()["address"].toInteger()));

    // TU-local data and functions do not appear in the external bindings.
    const auto data = tu["dataSymbols"].toObject(), sections = tu["sections"].toObject();
    for (auto i = data.begin(); i != data.end(); ++i) {
        const auto base = sections[i.key()].toInteger();
        for (const auto &row : i->toArray()) {
            const auto item = row.toObject();
            member.bindings.insert(item["symbol"].toString(),
                                   quint32(base + item["offset"].toInteger()));
        }
    }
    if (importStorage) {
        const auto bss = tu["bssContract"].toObject();
        for (const auto &v : bss["commonSymbols"].toArray()) {
            const auto row = v.toObject();
            member.bindings.insert(row["symbol"].toString(), quint32(row["vramNumber"].toInteger()));
        }
        for (const auto &v : bss["staticSymbols"].toArray()) {
            const auto row = v.toObject();
            member.bindings.insert(row["symbol"].toString(),
                                   quint32(bss["staticBaseNumber"].toInteger() + row["offset"].toInteger()));
        }
    }
    for (const auto &row : tu["members"].toArray()) {
        const auto m = row.toObject();
        const auto name = m["symbol"].toString();
        const auto functions = m["functions"].toArray();
        if (functions.size() <= 1)
            continue;
        const auto base = member.bindings.value(name);
        for (const auto &v : functions) {
            const auto fn = v.toObject();
            member.bindings.insert(fn["symbol"].toString(), base + fn["offset"].toInt());
        }
        // Leave the local helpers in the same physical owner intact.
        if (name == symbol) {
            const int entrySize = functions.first().toObject()["bytes"].toInt();
            if (entrySize <= 0 || (entrySize & 3) || quint32(entrySize) > member.size)
                throw Error("Invalid function extent for " + symbol);
            member.size = quint32(entrySize);
        }
    }
    member.digest = sha256(retail.left(member.size));
    return member;
}

VerifiedTuMember findMember(const QJsonArray &sources, const std::variant<QString, quint32> &owner,
                            bool importStorage) {
    const auto *symbol = std::get_if<QString>(&owner);
    for (const auto &value : sources) {
        const auto tu = value.toObject();
        const auto targets = tu["targetRanges"].toObject();
        if (symbol) {
            if (targets.contains(*symbol))
                return verifiedMember(tu, *symbol, importStorage);
            continue;
        }
        for (auto it = targets.begin(); it != targets.end(); ++it) {
            const auto first = it->toArray().first().toObject();
            if (first["start"].toInteger() == std::get<quint32>(owner))
                return verifiedMember(tu, it.key(), importStorage);
        }
    }
    throw Error("Unknown accepted C member: " +
                (symbol ? *symbol : QString::number(std::get<quint32>(owner), 16)));
}

bool availableRam(quint32 address, quint32 size) {
    const auto end = quint64(address) + size;
    return size && !(address & 3) && address >= 0x80000000U && end <= 0x80800000ULL &&
           (end <= UserExtensionPlacement::ramBase || address >= UserExtensionPlacement::ramEnd);
}
} // namespace

QByteArray acceptedTuHeadersDigest(const QString &tuIncludes) {
    if (tuIncludes.isEmpty())
        return {};
    const auto &lib = patchLibrary();
    return (tuIncludes == lib.headers.path()) ? lib.catalogSha256 : QByteArray{};
}

VerifiedTuMember verifiedTuMember(const QString &symbol) {
    return findMember(patchLibrary().sources, symbol, true);
}

QByteArray battlePatch(quint32 start) {
    static const auto sources =
        QJsonDocument::fromJson(readBuildFile(":/generated/battle-patches.json")).object();
    const auto text = sources[QString::number(start)].toString().toUtf8();
    if (text.isEmpty()) throw Error("Missing battle C owner " + QString::number(start, 16));
    return text;
}

QMap<QString, QByteArray> gameHeaders(const QStringList &names) {
    QMap<QString, QByteArray> result;
    for (const auto &name : names)
        result.insert(name, readBuildFile(patchLibrary().headers.filePath("include/" + name)));
    return result;
}

CompiledModule Compiler::compileTuPatch(const QByteArray &source, const QString &directory,
                                        const QString &name, const TuPatch &patch) const {
    const auto &library = patchLibrary();
    auto member = findMember(library.sources, patch.owner, bool(patch.relocate));
    const auto allocation =
        patch.expansion.value_or(TuPatch::Allocation{member.address, member.size});
    if (!availableRam(allocation.address, allocation.capacity))
        throw Error("Invalid C patch allocation or overlap with the user Expansion Pak arena");
    if (patch.expansion && allocation.address < quint64(member.address) + member.size &&
        member.address < quint64(allocation.address) + allocation.capacity)
        throw Error("C module overlaps its retail member: " + member.symbol);
    if (patch.relocate) {
        member.bindings.remove(member.symbol);
        for (auto it = member.bindings.begin(); it != member.bindings.end(); ++it) {
            const auto relocated = patch.relocate(it.value());
            if (relocated != it.value() && !availableRam(relocated & ~3U, 4))
                throw Error("Invalid relocated TU import: " + it.key());
            it.value() = relocated;
        }
    } else if (!patch.expansion) {
        member.bindings.remove(member.symbol);
    }
    for (auto it = patch.entries.cbegin(); it != patch.entries.cend(); ++it) {
        if (!availableRam(it.value(), 4) || it.key() == member.symbol ||
            member.bindings.contains(it.key()))
            throw Error("Invalid or conflicting C patch entry: " + it.key());
        member.bindings.insert(it.key(), it.value());
    }
    for (auto it = patch.data.cbegin(); it != patch.data.cend(); ++it) {
        if (it.key() == member.symbol || !availableRam(it.value() & ~3U, 4) ||
            (member.bindings.contains(it.key()) && member.bindings[it.key()] != it.value() &&
             it.key() != "g_class_records" && it.key() != "D_801EF3B8"))
            throw Error("Invalid C patch data binding: " + it.key());
        member.bindings.insert(it.key(), it.value());
    }
    for (auto it = patch.romData.cbegin(); it != patch.romData.cend(); ++it) {
        if (it.value() < 0x2800000 || it.value() >= 0x4000000 || (it.value() & 15) ||
            it.key() == member.symbol || member.bindings.contains(it.key()))
            throw Error("Invalid C patch cartridge binding: " + it.key());
        member.bindings.insert(it.key(), it.value());
    }
    const bool expansion = patch.expansion.has_value();
    QJsonObject layout;
    if (patch.rebuildTables) {
        if (expansion || patch.inlineTables || patch.verifyTables || member.tables.isEmpty())
            throw Error("Expected a bounded switch table owner: " + member.symbol);
        const auto base = member.tables.first().toObject()["address"].toInteger();
        int extent = 0;
        QJsonArray tables;
        for (const auto &value : member.tables) {
            auto table = value.toObject();
            const int start = table["start"].toInt(), size = table["size"].toInt();
            if (size <= 0 || (size & 3) || table["address"].toInteger() != base + extent ||
                sha256(acceptedRomBytes(start, size)) != table["sha256"].toString().toLatin1())
                throw Error("Unverified switch allocation: " + member.symbol);
            table["offset"] = extent;
            extent += size;
            tables.append(table);
        }
        layout = {{"tables", tables}, {"size", int(member.size)}, {"relocated", true},
                  {"padToOwner", true}, {"rebuildTables", true}};
    } else if (patch.verifyTables) {
        if (expansion || member.tables.size() != 1)
            throw Error("Expected one retail constant section: " + member.symbol);
        layout = {{"tables", member.tables}, {"size", int(member.size)},
                  {"relocated", true}, {"padToOwner", true}};
    }
    const auto bytes = compileAtLayout(source, directory, name, allocation.address, ".text", patch.headers,
                                       member.bindings, expansion || patch.inlineTables, layout, library.headers.path(),
                                       member.start);
    auto module =
        readLinkedModule(directory, name, allocation.address, bytes, member.bindings, expansion || patch.inlineTables,
                         patch.verifyTables || patch.rebuildTables);
    if (patch.rebuildTables) {
        const auto elf = readBuildFile(QDir(directory).filePath(name + ".elf"));
        const auto data = elfSectionBytes(elf, ".rodata");
        for (const auto &value : layout["tables"].toArray()) {
            const auto table = value.toObject();
            const int start = table["start"].toInt(), size = table["size"].toInt();
            const auto tableBytes = data.mid(table["offset"].toInt(), size);
            if (tableBytes.size() != size)
                throw Error("Truncated switch table: " + member.symbol);
            module.tables.insert(start, tableBytes);
        }
    }
    if (expansion) {
        if (quint64(module.bytes.size()) > allocation.capacity)
            throw Error("Compiled C module exceeds its allocation: " + name);
    } else {
        if (module.entries.value(member.symbol) != member.address)
            throw Error("C patch entry does not match its retail address: " + member.symbol);
        module.bytes = module.fitOwner(member.size);
    }
    return module;
}

QJsonObject Compiler::acceptedOwner(quint32 romStart) const {
    const auto catalog = QJsonDocument::fromJson(readBuildFile(nativeRoot_ + "/game/accepted/owners.json")).object();
    for (const auto &value : catalog["owners"].toArray())
        if (value.toObject()["start"].toInteger() == romStart)
            return value.toObject();
    throw Error("Missing accepted C owner: " + QString::number(romStart, 16));
}
QByteArray Compiler::compileAcceptedOwner(quint32 romStart, const QString &directory,
                                           const QString &name) const {
    return compileQualifiedOwner(acceptedOwner(romStart), directory, name).code;
}

QByteArray splitAssemblyFunctions(const QByteArray &asmBytes) {
    auto validIdent = [](const QByteArray &name) {
        if (name.isEmpty())
            return false;
        auto okChar = [](char c, bool first) {
            return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_' || c == '.' ||
                   c == '$' || (!first && c >= '0' && c <= '9');
        };
        if (!okChar(name.at(0), true))
            return false;
        for (qsizetype i = 1; i < name.size(); ++i)
            if (!okChar(name.at(i), false))
                return false;
        return true;
    };
    auto isDotLocalLabel = [](const QByteArray &code) {
        if (code.size() < 3 || !code.startsWith(".L") || !code.endsWith(':'))
            return false;
        for (qsizetype i = 2; i < code.size() - 1; ++i) {
            const char c = code.at(i);
            const bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                            (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '$';
            if (!ok)
                return false;
        }
        return true;
    };
    auto isTextSectionReturn = [](const QByteArray &code) {
        if (code == ".text")
            return true;
        if (!code.startsWith(".section"))
            return false;
        if (code.size() <= 8 || (code.at(8) != ' ' && code.at(8) != '\t'))
            return false;
        QByteArray rest = code.mid(8).trimmed();
        const qsizetype comma = rest.indexOf(',');
        if (comma >= 0)
            rest = rest.left(comma).trimmed();
        return rest == ".text";
    };

    const QList<QByteArray> lines = asmBytes.split('\n');
    QByteArray out;
    out.reserve(asmBytes.size() + 4096);
    QByteArray curFn;
    QByteArray endingFn;

    for (qsizetype i = 0; i < lines.size(); ++i) {
        QByteArray rawLine = lines.at(i);
        if (rawLine.endsWith('\r'))
            rawLine.chop(1);

        QByteArray code = rawLine;
        const qsizetype hash = code.indexOf('#');
        if (hash >= 0)
            code = code.left(hash);
        code = code.trimmed();

        if (!endingFn.isEmpty()) {
            if (code.isEmpty() || isDotLocalLabel(code)) {
                out.append(rawLine);
                out.append('\n');
                continue;
            }
            if (code.startsWith(".size") && code.size() > 5 &&
                (code.at(5) == ' ' || code.at(5) == '\t')) {
                out.append(rawLine);
                out.append('\n');
                out.append("\t.text\n");
                endingFn.clear();
                continue;
            }
            out.append("\t.text\n");
            endingFn.clear();
        }

        if (code.startsWith(".ent") && code.size() > 4 &&
            (code.at(4) == ' ' || code.at(4) == '\t')) {
            QByteArray arg = code.mid(4).trimmed();
            qsizetype endTok = 0;
            while (endTok < arg.size() && arg.at(endTok) != ' ' && arg.at(endTok) != '\t' &&
                   arg.at(endTok) != ',')
                ++endTok;
            const QByteArray fnName = arg.left(endTok);
            if (!validIdent(fnName))
                throw Error("Invalid .ent function name in compiled assembly: " +
                            QString::fromLatin1(fnName));
            if (!curFn.isEmpty())
                throw Error("Nested .ent function in compiled assembly: " +
                            QString::fromLatin1(fnName));
            curFn = fnName;
            out.append("\t.section .text.");
            out.append(curFn);
            out.append(",\"ax\",@progbits\n\t.align\t2\n");
            out.append(rawLine);
            out.append('\n');
            continue;
        }

        if (code.startsWith(".end") &&
            (code.size() == 4 || code.at(4) == ' ' || code.at(4) == '\t')) {
            out.append(rawLine);
            out.append('\n');
            if (!curFn.isEmpty()) {
                endingFn = curFn;
                curFn.clear();
            }
            continue;
        }

        if (!curFn.isEmpty() && isTextSectionReturn(code)) {
            out.append("\t.section .text.");
            out.append(curFn);
            out.append(",\"ax\",@progbits\n");
            continue;
        }

        out.append(rawLine);
        if (i + 1 < lines.size())
            out.append('\n');
    }

    if (!endingFn.isEmpty())
        out.append("\t.text\n");
    return out;
}

QByteArray Compiler::buildProducerObject(const QString &dir, const QJsonObject &plan, bool projected) const {
    return buildProducerObjects(dir, plan, projected, nullptr);
}

QByteArray Compiler::buildProducerObjects(const QString &dir, const QJsonObject &plan, bool projected,
                                          QByteArray *splitObjectOut) const {
    run("cpp.exe", {"-P", "-undef", "-nostdinc", "-D__mips=3", "-D__mips__", "-D_MIPSEB",
                    "-D__MIPSEB__", "-I", "include", "-I", ".", "source.c", "source.i"}, dir);
    run("cc1.exe", plan["cc1"].toVariant().toStringList(), dir);
    const auto assemblyPath = QDir(dir).filePath("source.s");
    if (projected) {
        // Only section directives can change. The authenticated object digest below
        // covers the entire result before any ELF metadata projection.
        auto lines = readBuildFile(assemblyPath).split('\n');
        for (const auto &v : plan["directives"].toArray()) {
            const auto row = v.toArray();
            const int index = row.at(0).toInt(-1);
            if (index < 0 || index >= lines.size()) throw Error("Invalid TU directive");
            lines[index] = row.at(1).toString().toLatin1();
        }
        writeTempFile(assemblyPath, lines.join('\n'));
    }
    const auto assembleArgs = plan["assemble"].toVariant().toStringList();
    run("mips-kmc-elf-as.exe", assembleArgs, dir);
    const auto objectPath = QDir(dir).filePath("source.o");
    auto object = readBuildFile(objectPath);
    if (projected && sha256(object) != plan["objectSha256"].toString().toLower().toLatin1())
        throw Error("Unexpected compiler object for " + dir);
    if (!projected && splitObjectOut) {
        const QByteArray splitAsm = splitAssemblyFunctions(readBuildFile(assemblyPath));
        writeTempFile(QDir(dir).filePath("split.s"), splitAsm);
        QStringList splitArgs = assembleArgs;
        for (auto &arg : splitArgs) {
            if (arg == "source.s")
                arg = "split.s";
            else if (arg == "source.o")
                arg = "split.o";
        }
        run("mips-kmc-elf-as.exe", splitArgs, dir);
        *splitObjectOut = readBuildFile(QDir(dir).filePath("split.o"));
    }
    return object;
}

CompiledOwner Compiler::compileTuOwner(const QJsonObject &owner, const QString &directory,
                                       const QString &name) const {
    if (producerPlans_.isEmpty())
        producerPlans_ = QJsonDocument::fromJson(readBuildFile(nativeRoot_ + "/generated/runtime-producers.json")).object();
    const auto producer = owner["producer"].toObject();
    const auto path = producer["source"].toString();
    const auto plan = producerPlans_[path].toObject();
    const auto symbol = owner["symbol"].toString();
    const auto ranges = plan["targetRanges"].toObject()[symbol].toArray();
    const auto offset = producer["memberOffset"].toInteger(-1);
    const auto address = owner["address"].toInteger();
    if (ranges.isEmpty() || path != "game/" + owner["source"].toString() ||
        plan["tuId"] != producer["tuId"] || plan["text"] != producer["textSection"] ||
        plan["compilerProfile"] != producer["compilerProfile"] || plan["address"] != producer["address"] ||
        plan["bindings"] != owner["symbols"] || offset < 0 || plan["address"].toInteger() + offset != address ||
        plan["sourceSha256"].toString().toLower() != owner["sourceSha256"].toString())
        throw Error("Inconsistent accepted producer metadata: " + symbol);

    // Keep the producer key independent of the requesting member and work directory.
    const auto source = readBuildFile(nativeRoot_ + "/" + path);
    if (sha256(source) != owner["sourceSha256"].toString().toLatin1())
        throw Error("Changed accepted producer: " + path);
    QMap<QString, QByteArray> headers;
    const auto inputs = owner["headers"].toArray(), expected = plan["headers"].toArray();
    if (inputs.size() != expected.size()) throw Error("Incomplete accepted producer headers");
    for (int i = 0; i < inputs.size(); ++i) {
        const auto h = inputs[i].toObject(), spec = expected[i].toObject();
        const auto file = spec["file"].toString();
        const auto bytes = readBuildFile(nativeRoot_ + "/" + file);
        if (file != "game/" + h["source"].toString() ||
            spec["path"].toString() != "include/" + h["name"].toString() ||
            spec["sha256"].toString().toLower() != h["sha256"].toString() ||
            sha256(bytes) != h["sha256"].toString().toLatin1())
            throw Error("Changed accepted header: " + file);
        headers.insert(spec["path"].toString(), bytes);
    }
    const auto recipe = QJsonDocument(plan).toJson(QJsonDocument::Compact);
    const auto unit = sha256(recipe);
    const auto key = cache_.key(source, recipe);
    auto linked = linkedProducers_.value(unit);
    const bool first = linked.isEmpty();
    if (first) linked = cache_.load(key, {".elf"}).value(".elf");
    const bool compile = linked.isEmpty();
    if (compile) {
        if (activity_) activity_("Compiling " + name, 0, 4);
        if (!QDir().mkpath(directory)) throw Error("Cannot create producer build directory");
        QTemporaryDir work(QDir(directory).filePath("producer-XXXXXX"));
        if (!work.isValid()) throw Error("Cannot create producer workspace");
        for (auto it = headers.cbegin(); it != headers.cend(); ++it) {
            const auto file = work.filePath(it.key());
            if (!QDir().mkpath(QFileInfo(file).absolutePath())) throw Error("Cannot stage producer header");
            writeTempFile(file, it.value());
        }
        writeTempFile(work.filePath("source.c"), source);
        auto object = buildProducerObject(work.path(), plan, true);
        const auto objectPath = work.filePath("source.o");
        projectTuObject(object, plan);
        writeTempFile(objectPath, object);
        writeTempFile(work.filePath("source.ld"), plan["script"].toString().toLatin1());
        run("mips-kmc-elf-ld.exe", {"-EB", "-m", "elf32bmip", "-T", "source.ld", "-o",
                                   "source.elf", "source.o"}, work.path());
        linked = readBuildFile(work.filePath("source.elf"));
    }
    CompiledOwner result;
    const auto parts = owner["text"].toArray();
    if (parts.size() != ranges.size()) throw Error("Incomplete accepted member: " + symbol);
    for (int i = 0; i < parts.size(); ++i) {
        const auto p = parts[i].toObject(), r = ranges[i].toObject();
        if (p["symbol"] != symbol || p["section"] != ".text" ||
            p["offset"].toInteger() != offset + result.code.size() ||
            p["start"].toInteger() != owner["start"].toInteger() + result.code.size() ||
            p["start"] != r["start"] || p["address"] != r["address"] || p["size"] != r["size"])
            throw Error("Unexpected accepted member range: " + symbol);
        result.code += extractTuPart(linked, plan, p, symbol);
    }
    if (result.code.size() != owner["size"].toInt() || sha256(result.code) != owner["sha256"].toString().toLatin1())
        throw Error("Compiled accepted C differs from retail: " + symbol);
    QMap<quint32, QJsonObject> tables;
    for (const auto &v : plan["tables"].toArray()) {
        const auto p = v.toObject();
        if (p["symbol"] == symbol) tables.insert(quint32(p["start"].toInteger()), p);
    }
    for (const auto &v : owner["tables"].toArray()) {
        auto p = v.toObject();
        const auto at = quint32(p["start"].toInteger());
        p["sha256"] = p["sha256"].toString().toUpper();
        if (tables.take(at) != p) throw Error("Unexpected accepted table: " + symbol);
        result.tables.insert(at, extractTuPart(linked, plan, p, symbol));
    }
    if (!tables.isEmpty()) throw Error("Incomplete accepted tables: " + symbol);
    if (compile) cache_.store(key, {{".elf", linked}});
    if (first) linkedProducers_.insert(unit, linked);
    if (activity_) activity_((compile ? "Compiled " : "Reusing unchanged ") + name, 4, 4);
    return result;
}
CompiledOwner Compiler::compileQualifiedOwner(const QJsonObject &owner, const QString &directory,
                                               const QString &name) const {
    if (owner.contains("producer")) return compileTuOwner(owner, directory, name);
    auto authenticated = [this](const QJsonObject &row) {
        const auto data = readBuildFile(nativeRoot_ + "/game/" + row["source"].toString());
        if (sha256(data) != row["sha256"].toString().toLatin1())
            throw Error("Qualified C input changed: " + row["source"].toString());
        return data;
    };
    QMap<QString, QByteArray> headers;
    for (const auto &v : owner["headers"].toArray()) {
        const auto h = v.toObject();
        headers[h["name"].toString()] = authenticated(h);
    }
    QMap<QString, quint32> symbols;
    const auto bindings = owner["symbols"].toObject();
    for (auto it = bindings.begin(); it != bindings.end(); ++it)
        symbols[it.key()] = quint32(it->toInteger());
    auto input = owner;
    input["sha256"] = owner["sourceSha256"];
    CompiledOwner result;
    result.code = compileAtLayout(owner["config"].toString().toLatin1() + authenticated(input), directory, name,
        quint32(owner["address"].toInteger()), ".text", headers, symbols, false, owner, {},
        quint32(owner["start"].toInteger()));
    if (!owner["tables"].toArray().isEmpty()) {
        const auto data = elfSectionBytes(readBuildFile(QDir(directory).filePath(name + ".elf")), ".rodata");
        for (const auto &v : owner["tables"].toArray()) {
            const auto table = v.toObject();
            result.tables[quint32(table["start"].toInteger())] =
                data.mid(table["offset"].toInt(), table["size"].toInt());
        }
    }
    return result;
}
} // namespace lordly
