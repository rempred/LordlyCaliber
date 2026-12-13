#include "rebuild/campaign.h"
#include "rebuild/encounter_owners.h"
#include "engine/art_resource_links.h"
#include "rebuild/compiler.h"
#include "rebuild/export_plan.h"
#include "rebuild/export_contracts.h"
#include "rebuild/scene_logic.h"
#include "rebuild/new_campaign_runtime.h"
#include "engine/deleted_content.h"
#include "rebuild/goth_runtime.h"
#include "rebuild/accepted_rom.h"
#include "engine/user_extension.h"
#include "rebuild/user_patches.h"
#include "rebuild/persuasion.h"
#include "rebuild/weapon_status.h"
#include "engine/status_rules.h"
#include "rebuild/weapon_types.h"
#include "rebuild/attack_runtime.h"
#include "rebuild/animation_overrides.h"
#include "rebuild/body_markers.h"
#include "rebuild/body_selection.h"
#include "rebuild/pose_runtime.h"
#include "rebuild/body_visual_policy.h"
#include "engine/body_visual_policy.h"
#include "engine/action_text.h"
#include "engine/class_text.h"
#include "engine/location_text.h"
#include "engine/scenario_battlefields.h"
#include "engine/retail_event_gate.h"
#include "engine/battlefield_clone.h"
#include "engine/mission_tables.h"
#include "engine/dialogue_resources.h"
#include "engine/scene_program_resources.h"
#include "engine/shop_runtime.h"
#include "rebuild/class_runtime.h"
#include "rebuild/capacity_runtime.h"
#include "rebuild/day_night_runtime.h"
#include "rebuild/chaos_counter.h"
#include "rebuild/display_tools.h"
#include "rebuild/high_attack.h"
#include "rebuild/creature_rewards.h"
#include "rebuild/custom_encounters.h"
#include "rebuild/elf_references.h"
#include "rebuild/promotion_runtime.h"
#include "rebuild/scenario_rates.h"
#include "rebuild/scenario_members.h"
#include "rebuild/mission_runtime.h"
#include "rebuild/retail_event_gate_runtime.h"
#include "engine/squad_members.h"
#include "rebuild/shop_runtime.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <utility>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QVariant>
#include <algorithm>

namespace lordly {
static QByteArray readFile(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        throw Error("Cannot read " + path + ": " + file.errorString());
    auto result = file.readAll();
    if (result.size() != file.size())
        throw Error("Incomplete file read: " + path);
    return result;
}
Compiler::Compiler(QString toolsRoot, std::function<void(const QString &, int, int)> activity, QString nativeRoot)
    : root_(QDir(std::move(toolsRoot)).absolutePath()), nativeRoot_(std::move(nativeRoot)),
      activity_(std::move(activity)) {}
void Compiler::authenticate() const {
    const auto manifest = readFile(":/rebuild/toolchain.json");
    auto pins = QJsonDocument::fromJson(manifest)
                    .object()
                    .value("tools")
                    .toObject();
    if (pins.isEmpty())
        throw Error("Missing compiler authentication manifest");
    for (auto it = pins.begin(); it != pins.end(); ++it) {
        auto actual = QString::fromLatin1(sha256(readFile(QDir(root_).filePath(it.key()))));
        if (actual != it.value().toString())
            throw Error("Unrecognized N64 toolchain file: " + it.key());
    }
    cache_.enable(manifest);
}
void Compiler::run(const QString &tool, const QStringList &args, const QString &directory) const {
    QProcess p;
    p.setWorkingDirectory(directory);
    p.setProcessChannelMode(QProcess::MergedChannels);
    auto environment = QProcessEnvironment::systemEnvironment();
    for (const auto &key : {"C_INCLUDE_PATH", "CPLUS_INCLUDE_PATH", "OBJC_INCLUDE_PATH",
                            "DEPENDENCIES_OUTPUT", "SUNPRO_DEPENDENCIES"})
        environment.remove(QString::fromLatin1(key));
    p.setProcessEnvironment(environment);
    p.start(QDir(root_).filePath(tool), args);
    if (!p.waitForStarted(10000))
        throw Error("Cannot start " + tool + ": " + p.errorString());
    if (!p.waitForFinished(60000)) {
        p.kill();
        p.waitForFinished();
        throw Error(tool + " exceeded its build timeout");
    }
    if (p.exitStatus() != QProcess::NormalExit || p.exitCode() != 0)
        throw Error(tool + " failed:\n" + QString::fromLocal8Bit(p.readAll()));
}
QByteArray Compiler::compile(const QByteArray &source, const QString &directory,
                             const QString &name, quint32 address, const QString &section,
                             const QMap<QString, QByteArray> &headers,
                             const QMap<QString, quint32> &symbols,
                             bool inlineReadOnlyData) const {
    return compileAtLayout(source, directory, name, address, section, headers, symbols,
                           inlineReadOnlyData, {});
}
// Both the relocatable object and linked output use ELF32 big-endian sections.
static int findElfSectionHeader(const QByteArray &elf, const QByteArray &name) {
    if (elf.first(7) != QByteArray::fromHex("7f454c46010201") || elf.size() < 52 ||
        u16(elf, 18) != 8 || u16(elf, 46) != 40)
        throw Error("Expected an ELF32 big-endian MIPS object");
    const quint32 begin = u32(elf, 32), count = u16(elf, 48), names = u16(elf, 50);
    if (names >= count || quint64(begin) + count * 40 > quint64(elf.size()))
        throw Error("Invalid ELF section directory");
    const auto stringsAt = u32(elf, begin + names * 40 + 16);
    const auto stringsSize = u32(elf, begin + names * 40 + 20);
    if (quint64(stringsAt) + stringsSize > quint64(elf.size()))
        throw Error("Invalid ELF section names");
    const auto strings = elf.mid(stringsAt, stringsSize);
    for (quint32 i = 0; i < count; ++i) {
        const auto at = begin + i * 40, offset = u32(elf, at);
        if (offset >= stringsSize || strings.indexOf('\0', offset) < 0)
            throw Error("Invalid ELF section name");
        if (strings.mid(offset, strings.indexOf('\0', offset) - offset) == name)
            return int(at);
    }
    return -1;
}
static int elfSectionHeader(const QByteArray &elf, const QByteArray &name) {
    const int header = findElfSectionHeader(elf, name);
    if (header < 0)
        throw Error("Missing ELF section: " + QString::fromLatin1(name));
    return header;
}
static QByteArray elfSectionBytes(const QByteArray &elf, const QByteArray &name) {
    const int header = elfSectionHeader(elf, name);
    const auto offset = u32(elf, header + 16), size = u32(elf, header + 20);
    if (quint64(offset) + size > quint64(elf.size())) throw Error("ELF section outside file");
    return elf.mid(offset, size);
}
QByteArray Compiler::compileAtLayout(const QByteArray &source, const QString &directory,
                                     const QString &name, quint32 address, const QString &section,
                                     const QMap<QString, QByteArray> &headers,
                                     const QMap<QString, quint32> &symbols,
                                     bool inlineReadOnlyData, const QJsonObject &fixedLayout) const {
    const auto step = [&](int completed) {
        if (activity_) activity_("Compiling " + name, completed, fixedLayout.isEmpty() ? 5 : 4);
    };
    step(0);
    if (!QRegularExpression("^[a-zA-Z_][a-zA-Z0-9_]*$").match(name).hasMatch())
        throw Error("Invalid source unit name");
    if (section != ".text" && section != ".data")
        throw Error("Unsupported compiler output section");
    if (inlineReadOnlyData && section != ".text")
        throw Error("Inline constants require an executable module");
    if (!QDir().mkpath(directory))
        throw Error("Cannot create build directory");
    QDir dir(directory);
    auto input = dir.absoluteFilePath(name + ".c");
    auto preprocessed = dir.absoluteFilePath(name + ".i");
    auto assembly = dir.absoluteFilePath(name + ".compiler.s");
    auto object = dir.absoluteFilePath(name + ".o");
    auto script = dir.absoluteFilePath(name + ".ld");
    auto elf = dir.absoluteFilePath(name + ".elf");
    auto binary = dir.absoluteFilePath(name + ".bin");
    atomicWrite(input, source);
    QTemporaryDir headerDirectory(dir.absoluteFilePath(name + "_headers_XXXXXX"));
    if (!headerDirectory.isValid())
        throw Error("Cannot create source header directory");
    QDir includes(headerDirectory.path());
    for (auto it = headers.begin(); it != headers.end(); ++it) {
        if (!QRegularExpression("^[a-zA-Z_][a-zA-Z0-9_/-]*\\.h$").match(it.key()).hasMatch())
            throw Error("Invalid source header name");
        if (!QDir().mkpath(QFileInfo(includes.absoluteFilePath(it.key())).absolutePath()))
            throw Error("Cannot create source header folder");
        atomicWrite(includes.absoluteFilePath(it.key()), it.value());
    }
    // The executable runs on Windows; its input describes the N64 target.
    // Suppress host include paths and host predefined platform macros.
    run("cpp.exe",
        {"-P", "-undef", "-nostdinc", "-D__mips=3", "-D__mips__", "-D_MIPSEB", "-D__MIPSEB__",
         "-I-", "-I", includes.absolutePath(), input, preprocessed},
        directory);
    step(1);
    QStringList flags = {
        "-quiet",     "-O2", "-meb",     "-mips3",        "-mgp32",       "-mfp32",
        "-G",         "0",   "-fno-PIC", "-mno-abicalls", "-fno-builtin", "-funsigned-char",
        preprocessed, "-o",  assembly};
    const QStringList assemble = {
        "-G", "0", "-mips3", "-mabi=32", "-force-n64align", "-EB", "-o", object, assembly};
    QByteArray bindings;
    for (auto it = symbols.begin(); it != symbols.end(); ++it) {
        if (!QRegularExpression("^[a-zA-Z_][a-zA-Z0-9_]*$").match(it.key()).hasMatch())
            throw Error("Invalid linked symbol name");
        bindings += QString("%1 = 0x%2;\n").arg(it.key()).arg(it.value(), 0, 16).toLatin1();
    }
    QByteArray constants;
    const auto tables = fixedLayout["tables"].toArray();
    if (!tables.isEmpty())
        constants = QString(" .rodata 0x%1 : { *(.rodata) }")
                        .arg(tables.first().toObject()["address"].toInteger(), 0, 16).toLatin1();
    // The KMC linker can leave an orphan .scommon at address zero. Group it
    // with BSS so binary extraction omits it and compileModule sees its size.
    const QString bss = fixedLayout.isEmpty() && section == ".text"
        ? " .bss : { *(.bss) *(.sbss) *(.scommon) *(COMMON) }" : "";
    const auto linkScript = bindings + QString("SECTIONS { %1 0x%2 : { *(%1) %3 } %4%5 }\n")
                                       .arg(section)
                                       .arg(address, 0, 16)
                                       .arg(inlineReadOnlyData ? "*(.rodata) *(.rdata) *(.lit4) *(.lit8)" : "")
                                       .arg(QString::fromLatin1(constants))
                                       .arg(bss)
                                       .toLatin1();
    atomicWrite(script, linkScript);
    const QStringList link = {"-EB", "-m", "elf32bmip", "-T", script, "-o", elf, object};
    QStringList extract = {"-O", "binary"};
    // GNU 2.6 predates --only-section.
    for (const auto &other : {".text", ".data", ".bss", ".rdata", ".reginfo", ".pdr", ".mdebug",
                              ".comment", ".lit4", ".lit8"})
        if (section != QLatin1String(other))
            extract << "--remove-section=" + QString::fromLatin1(other);
    extract << elf << binary;
    auto command = [&](QStringList args) {
        for (auto &arg : args) arg.replace(dir.absolutePath(), "$BUILD");
        return QJsonArray::fromStringList(args);
    };
    const bool wordAligned = !fixedLayout.isEmpty() || name.startsWith("lc_user_") ||
                             name == "experience_owner" || name == "lc_pak_import" ||
                             name == "lc_pak_export" || name == "day_night_transforms" ||
                             name == "world_day_night_cleanup";
    const auto recipe = QJsonDocument(QJsonObject{
        {"name", name}, {"cc1", command(flags)}, {"as", command(assemble)},
        {"ld", command(link)}, {"objcopy", command(extract)},
        {"script", QString::fromLatin1(linkScript)}, {"fixedLayout", fixedLayout},
        {"textAlign", wordAligned ? 4 : 16}
    }).toJson(QJsonDocument::Compact);
    const auto resolvedSource = readFile(preprocessed);
    // Preprocessing always runs: header changes, external includes and __FILE__ /
    // __TIME__ are resolved before reuse. Inline assembler file dependencies are
    // not represented in that output, so such units compile normally.
    const auto cacheKey = (resolvedSource.contains(".incbin") || resolvedSource.contains(".include"))
        ? QByteArray{} : cache_.key(resolvedSource, recipe);
    QStringList artifacts = {".compiler.s", ".o", ".elf"};
    if (fixedLayout.isEmpty()) artifacts << ".bin";
    const auto cached = cache_.load(cacheKey, artifacts);
    const bool reused = !cached.isEmpty();
    if (reused) {
        for (auto it = cached.begin(); it != cached.end(); ++it)
            atomicWrite(dir.absoluteFilePath(name + it.key()), it.value());
        if (activity_) activity_("Reusing unchanged " + name, 4, fixedLayout.isEmpty() ? 5 : 4);
    } else {
        run("cc1.exe", flags, directory);
        step(2);
        if (name.startsWith("lc_user_")) {
            const auto listing = QString::fromLatin1(readFile(assembly));
            const QRegularExpression external("\\.(?:include|incbin|macro|irp|irpc|altmacro|mri|rept|appfile|list)(?:\\s|$)", QRegularExpression::CaseInsensitiveOption);
            if (external.match(listing).hasMatch() || listing.contains("#APP"))
                throw Error("Use an assembly patch for handwritten instructions. File-reading assembler directives are unsupported.");
        }
        run("mips-kmc-elf-as.exe", assemble, directory);
        step(3);
        if (wordAligned) {
            auto bytes = readFile(object);
            // Original functions may begin at any word; keep their exact instructions.
            put32(bytes, elfSectionHeader(bytes, ".text") + 32, 4);
            if (!tables.isEmpty()) {
                const auto rodata = elfSectionHeader(bytes, ".rodata");
                if (u32(bytes, rodata + 4) != 1)
                    throw Error("Expected PROGBITS read-only data section: " + name);
                put32(bytes, rodata + 8, 2);
                put32(bytes, rodata + 32, 4);
            }
            atomicWrite(object, bytes);
        }
        run("mips-kmc-elf-ld.exe", link, directory);
    }
    const auto remember = [&] {
        if (reused || cacheKey.isEmpty()) return;
        QMap<QString, QByteArray> files;
        for (const auto &suffix : artifacts)
            files[suffix] = readFile(dir.absoluteFilePath(name + suffix));
        cache_.store(cacheKey, files);
    };
    if (!fixedLayout.isEmpty()) {
        const auto linked = readFile(elf);
        auto code = elfSectionBytes(linked, ".text");
        const int size = fixedLayout["size"].toInt();
        if (fixedLayout["padToOwner"].toBool() && code.size() < size)
            code.append(QByteArray(size - code.size(), 0));
        if (u32(linked, elfSectionHeader(linked, ".text") + 12) != address ||
            size <= 0 || code.size() < size || code.sliced(size) != QByteArray(code.size() - size, 0) ||
            (!fixedLayout["relocated"].toBool() &&
             sha256(code.first(size)) != fixedLayout["sha256"].toString().toLatin1()))
            throw Error("Compiled accepted C differs from its qualified original owner: " + name);
        if (!tables.isEmpty()) {
            const auto data = elfSectionBytes(linked, ".rodata");
            int extent = 0;
            for (const auto &value : tables) {
                const auto table = value.toObject();
                const int offset = table["offset"].toInt(), length = table["size"].toInt();
                if (offset != extent || length <= 0 || offset + length > data.size() ||
                    quint64(u32(linked, elfSectionHeader(linked, ".rodata") + 12)) + offset !=
                        quint64(table["address"].toInteger()) ||
                    sha256(data.mid(offset, length)) != table["sha256"].toString().toLatin1())
                    throw Error("Compiled C switch table differs from its qualified original");
                extent += length;
            }
            // The assembler rounds read-only sections to 16 bytes. Qualified
            // adaptations may own only the original table, never its neighbours.
            if (extent != data.size() &&
                (data.size() - extent >= 16 ||
                 data.sliced(extent) != QByteArray(data.size() - extent, 0)))
                throw Error("Unexpected compiled C table extent");
        }
        step(4);
        remember();
        return code.first(size);
    }
    step(4);
    if (!reused) run("mips-kmc-elf-objcopy.exe", extract, directory);
    remember();
    step(5);
    return readFile(binary);
}
QJsonObject Compiler::acceptedOwner(quint32 romStart) const {
    const auto catalog = QJsonDocument::fromJson(readFile(nativeRoot_ + "/game/accepted/owners.json")).object();
    for (const auto &value : catalog["owners"].toArray())
        if (value.toObject()["start"].toInteger() == romStart)
            return value.toObject();
    throw Error("Missing accepted C owner: " + QString::number(romStart, 16));
}
QByteArray Compiler::compileAcceptedOwner(quint32 romStart, const QString &directory,
                                           const QString &name) const {
    return compileQualifiedOwner(acceptedOwner(romStart), directory, name).code;
}

CompiledOwner Compiler::compileTuOwner(const QJsonObject &owner, const QString &directory,
                                       const QString &name) const {
    if (producerPlans_.isEmpty())
        producerPlans_ = QJsonDocument::fromJson(readFile(nativeRoot_ + "/generated/runtime-producers.json")).object();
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
    const auto source = readFile(nativeRoot_ + "/" + path);
    if (sha256(source) != owner["sourceSha256"].toString().toLatin1())
        throw Error("Changed accepted producer: " + path);
    QMap<QString, QByteArray> headers;
    const auto inputs = owner["headers"].toArray(), expected = plan["headers"].toArray();
    if (inputs.size() != expected.size()) throw Error("Incomplete accepted producer headers");
    for (int i = 0; i < inputs.size(); ++i) {
        const auto h = inputs[i].toObject(), spec = expected[i].toObject();
        const auto file = spec["file"].toString();
        const auto bytes = readFile(nativeRoot_ + "/" + file);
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
            atomicWrite(file, it.value());
        }
        atomicWrite(work.filePath("source.c"), source);
        run("cpp.exe", {"-P", "-undef", "-nostdinc", "-D__mips=3", "-D__mips__", "-D_MIPSEB",
                        "-D__MIPSEB__", "-I", "include", "-I", ".", "source.c", "source.i"}, work.path());
        run("cc1.exe", plan["cc1"].toVariant().toStringList(), work.path());
        // Only section directives can change. The authenticated object digest below
        // covers the entire result before any ELF metadata projection.
        const auto assembly = work.filePath("source.s");
        auto lines = readFile(assembly).split('\n');
        for (const auto &v : plan["directives"].toArray()) {
            const auto row = v.toArray();
            const int index = row.at(0).toInt(-1);
            if (index < 0 || index >= lines.size()) throw Error("Invalid TU directive");
            lines[index] = row.at(1).toString().toLatin1();
        }
        atomicWrite(assembly, lines.join('\n'));
        run("mips-kmc-elf-as.exe", plan["assemble"].toVariant().toStringList(), work.path());
        const auto objectPath = work.filePath("source.o");
        auto object = readFile(objectPath);
        if (sha256(object) != plan["objectSha256"].toString().toLower().toLatin1())
            throw Error("Unexpected compiler object for " + path);
        // compile-producer limits these writes to ELF headers, relocations and
        // symbol records, including absolute BSS and COMMON definitions.
        for (const auto &v : plan["metadata"].toArray()) {
            const auto row = v.toArray();
            const int at = row.at(0).toInt(-1);
            const auto data = QByteArray::fromHex(row.at(1).toString().toLatin1());
            if (at < 0 || at > object.size()) throw Error("Invalid TU projection");
            object.replace(at, data.size(), data);
        }
        atomicWrite(objectPath, object);
        atomicWrite(work.filePath("source.ld"), plan["script"].toString().toLatin1());
        run("mips-kmc-elf-ld.exe", {"-EB", "-m", "elf32bmip", "-T", "source.ld", "-o",
                                   "source.elf", "source.o"}, work.path());
        linked = readFile(work.filePath("source.elf"));
    }
    auto extract = [&](const QJsonObject &part) {
        const auto section = part["section"].toString().toLatin1();
        const auto bytes = elfSectionBytes(linked, section);
        const auto start = part["offset"].toInteger(-1), size = part["size"].toInteger();
        const auto base = u32(linked, elfSectionHeader(linked, section) + 12);
        const auto pad = part["trailingZeroPadding"].toInteger();
        // Auxiliary projections can scatter a single input section across ROM.
        // Their individual addresses are authenticated against the plan below.
        if (start < 0 || size <= 0 || start > bytes.size() - size || pad < 0 || pad > bytes.size() - start - size ||
            base != plan["sections"].toObject()[part["section"].toString()].toInteger(-1) ||
            ((part["code"].toInt() || plan.contains("tuId") || plan["projections"].toArray().isEmpty()) &&
             base + start != part["address"].toInteger()) ||
            bytes.mid(start + size, pad) != QByteArray(pad, 0) ||
            sha256(bytes.mid(start, size + pad)) != part["sha256"].toString().toLower().toLatin1())
            throw Error("Invalid accepted member region: " + symbol);
        return bytes.mid(start, size);
    };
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
        result.code += extract(p);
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
        result.tables.insert(at, extract(p));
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
        const auto data = readFile(nativeRoot_ + "/game/" + row["source"].toString());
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
    result.code = compileAtLayout(authenticated(input), directory, name,
        quint32(owner["address"].toInteger()), ".text", headers, symbols, false, owner);
    if (!owner["tables"].toArray().isEmpty()) {
        const auto data = elfSectionBytes(readFile(QDir(directory).filePath(name + ".elf")), ".rodata");
        for (const auto &v : owner["tables"].toArray()) {
            const auto table = v.toObject();
            result.tables[quint32(table["start"].toInteger())] =
                data.mid(table["offset"].toInt(), table["size"].toInt());
        }
    }
    return result;
}
void Compiler::setProjectModules(const QJsonArray &patches) {
    for(const auto &v:patches) {
        const auto patch=v.toObject();
        if(!patch.contains("module") || !patch["enabled"].toBool(true)) continue;
        const auto name=patch["module"].toString();
        if(projectModules_.contains(name)) throw Error("Two enabled patches replace build module "+name);
        projectModules_[name]=patch;
    }
}
void Compiler::verifyProjectModules(QStringList &report) const {
    for(const auto &name:projectModules_.keys()) {
        if(!builtProjectModules_.contains(name))
            throw Error("Enabled patch requires a build module unused by this project: "+name);
        report << "Recompiled project source patch "+projectModules_[name]["id"].toString()+" for "+name;
    }
}
CompiledModule Compiler::compileModule(const QByteArray &source, const QString &directory,
                                       const QString &name, quint32 address,
                                       const QMap<QString, QByteArray> &headers,
                                       const QMap<QString, quint32> &symbols,
                                       bool inlineReadOnlyData) const {
    const auto recordModule = [&](const CompiledModule &built, const QJsonObject &patch = {}) {
        if (!moduleInventory_) return;
        QJsonObject bindings;
        for(auto it=symbols.cbegin();it!=symbols.cend();++it) bindings[it.key()]=qint64(it.value());
        QJsonObject entries;
        for(auto it=built.entries.cbegin();it!=built.entries.cend();++it) entries[it.key()]=qint64(it.value());
        const auto effective=patch.isEmpty()?source:patch["source"].toString().toUtf8();
        QJsonObject row{{"name",name},{"address",qint64(address)},{"size",built.bytes.size()},
            {"sourceSha256",QString::fromLatin1(sha256(effective))},{"source",QString::fromUtf8(effective)},
            {"originalSourceSha256",QString::fromLatin1(sha256(source))},{"entries",entries},
            {"headers",QJsonArray::fromStringList(headers.keys())},{"bindings",bindings}};
        if(!patch.isEmpty()) row["patchId"]=patch["id"];
        moduleInventory_->append(row);
    };
    if (projectModules_.contains(name)) {
        const auto &patch=projectModules_[name];
        if (sha256(source)!=patch["expectedSourceSha256"].toString().toLower().toLatin1())
            throw Error("Game source for module " + name + " differs from the patch baseline");
        validateModuleSource(patch["source"].toString(),headers);
        // Use the same placement, headers and bindings as the ordinary feature.
        // A missing exported entry must fail here before a caller can emit a jump to zero.
        Compiler baseline(*this);
        baseline.projectModules_.clear();
        baseline.moduleInventory_=nullptr;
        const auto original=baseline.compileModule(source,directory,name,address,headers,symbols,inlineReadOnlyData);
        const auto replacement=baseline.compileModule(patch["source"].toString().toUtf8(),directory,
            "lc_user_"+patch["id"].toString(),address,headers,symbols,inlineReadOnlyData);
        for (const auto &entry:original.entries.keys())
            if (!replacement.entries.contains(entry)) throw Error("Code patch removed module entry "+entry);
        builtProjectModules_.insert(name);
        recordModule(replacement,patch);
        return replacement;
    }
    CompiledModule result{
        compile(source, directory, name, address, ".text", headers, symbols, inlineReadOnlyData), address, {}};
    const auto elf = readFile(QDir(directory).filePath(name + ".elf"));
    auto range = [&](quint64 offset, quint64 length) {
        if (offset > quint64(elf.size()) || length > quint64(elf.size()) - offset)
            throw Error("Linked module contains a section outside its ELF file");
        return elf.mid(qsizetype(offset), qsizetype(length));
    };
    if (range(0, 7) != QByteArray::fromHex("7f454c46010201") || u16(elf, 16) != 2 ||
        u16(elf, 18) != 8 || u32(elf, 20) != 1 || u16(elf, 40) != 52 || u16(elf, 46) != 40)
        throw Error("Expected a linked ELF32 big-endian MIPS module");
    const quint32 sectionOffset = u32(elf, 32);
    const auto count = u16(elf, 48), nameIndex = u16(elf, 50);
    range(sectionOffset, quint64(count) * 40);
    auto section = [&](quint32 index) {
        if (index >= count)
            throw Error("Linked module has an invalid section index");
        return range(quint64(sectionOffset) + index * 40, 40);
    };
    auto contents = [&](const QByteArray &header) {
        return range(u32(header, 16), u32(header, 20));
    };
    auto string = [](const QByteArray &table, quint32 offset) {
        const auto end = table.indexOf(char(0), offset);
        if (offset >= quint32(table.size()) || end < 0)
            throw Error("Linked module contains an invalid string offset");
        return table.mid(offset, end - offset);
    };
    const auto names = contents(section(nameIndex));
    int textIndex = -1;
    for (int index = 0; index < count; ++index) {
        const auto header = section(index);
        const auto label = string(names, u32(header, 0));
        if (label == ".text") {
            if (textIndex >= 0 || u32(header, 12) != address || contents(header) != result.bytes)
                throw Error("Linked text does not match the extracted module");
            textIndex = index;
        } else if ((u32(header, 8) & 2) && u32(header, 20) && label != ".reginfo")
            throw Error("Code module requires a separate runtime data allocation: " +
                        QString::fromLatin1(label));
    }
    if (textIndex < 0 || result.bytes.isEmpty() ||
        quint64(address) + result.bytes.size() > 0x100000000ULL)
        throw Error("Missing or invalid linked text allocation");
    for (int index = 0; index < count; ++index) {
        const auto header = section(index);
        if (u32(header, 4) != 2)
            continue;
        const auto table = contents(header), labels = contents(section(u32(header, 24)));
        if (u32(header, 36) != 16 || table.size() % 16)
            throw Error("Invalid ELF32 symbol table");
        for (qsizetype offset = 0; offset < table.size(); offset += 16) {
            const auto info = u8(table, offset + 12);
            if ((info & 15) != 2)
                continue;
            const auto symbolName = QString::fromLatin1(string(labels, u32(table, offset)));
            const auto value = u32(table, offset + 4), size = u32(table, offset + 8);
            if (u16(table, offset + 14) != textIndex || value < address ||
                quint64(value) >= quint64(address) + result.bytes.size() || (value & 3) || !size ||
                size > quint64(address) + result.bytes.size() - value || symbolName.isEmpty() ||
                result.entries.contains(symbolName))
                throw Error("Invalid exported module function: " + symbolName);
            result.functionExtent = std::max(result.functionExtent, value - address + size);
            // Local functions constrain the extent but are not public entries.
            if ((info >> 4) == 1)
                result.entries[symbolName] = value;
        }
    }
    if (result.entries.isEmpty())
        throw Error("Compiled module has no exported functions: " + name);
    // A relocated module owns its constants as well as its functions. fitOwner
    // must never truncate a jump table merely because the final function ends.
    if (inlineReadOnlyData) result.functionExtent = quint32(result.bytes.size());
    result.addressReferences =
        readMipsAddressReferences(readFile(QDir(directory).filePath(name + ".o")), result, symbols);
    recordModule(result);
    return result;
}
QByteArray CompiledModule::fitOwner(qsizetype size) const {
    if (size < 0 || size < functionExtent || !functionExtent)
        throw Error("Compiled function exceeds its owner allocation");
    for (qsizetype offset = size; offset < bytes.size(); ++offset)
        if (bytes[offset] != 0)
            throw Error("Nonzero compiled bytes outside the function owner");
    auto fitted = bytes.first(std::min(size, bytes.size()));
    fitted.append(QByteArray(size - fitted.size(), 0));
    return fitted;
}
QByteArray Compiler::compileData(const QByteArray &bytes, const QString &directory,
                                 const QString &name) const {
    QByteArray source =
        "unsigned char " + name.toLatin1() + "[" + QByteArray::number(bytes.size()) + "] = {\n";
    for (qsizetype i = 0; i < bytes.size(); ++i) {
        source += QByteArray::number(u8(bytes, i));
        source += ",";
        if (i % 24 == 23)
            source += "\n";
    }
    source += "\n};\n";
    auto output = compile(source, directory, name, 0, ".data");
    if (output.size() < bytes.size() || output.first(bytes.size()) != bytes)
        throw Error("Compiled data differs from the authored records");
    for (qsizetype i = bytes.size(); i < output.size(); ++i)
        if (u8(output, i) != 0)
            throw Error("Unexpected nonzero compiler alignment bytes");
    return output.first(bytes.size());
}
namespace {
QByteArray rewriteAssemblySource(const QByteArray &rawSource, quint32 address,
                                 QMap<QString, quint32> &symbols, bool &explicitZeroJump,
                                 bool &hasDataDirectives) {
    static const QSet<QString> branchOps{
        "b",       "bal",     "beq",     "bne",     "beql",   "bnel",   "blez",   "bgtz",
        "bltz",    "bgez",    "blezl",   "bgtzl",   "bltzl",  "bgezl",  "bltzal", "bgezal",
        "bltzall", "bgezall", "beqz",    "bnez",    "beqzl",  "bnezl",  "blt",    "ble",
        "bgt",     "bge",     "bltu",    "bleu",    "bgtu",   "bgeu",   "bltl",   "blel",
        "bgtl",    "bgel",    "bltul",   "bleul",   "bgtul",  "bgeul",  "bc1f",   "bc1t",
        "bc1fl",   "bc1tl"};
    static const QRegularExpression labelRe(QStringLiteral("^(?:[A-Za-z_.$][\\w.$]*|\\d+)\\s*:\\s*"));
    static const QRegularExpression dataRe(
        QStringLiteral("^\\.(?:word|half|byte|float|double|space|ascii|asciz|string)\\b"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression insnRe(
        QStringLiteral("^([A-Za-z][A-Za-z0-9.]*)(?:\\s+(.*))?$"));
    static const QRegularExpression bareNumRe(
        QStringLiteral("^-?(?:0[xX][0-9a-fA-F]+|[0-9]+)$"));
    static const QRegularExpression rdramHexRe(
        QStringLiteral("^0[xX]([8aA]0[0-7][0-9a-fA-F]{5})$"));

    auto rewriteStatement = [&](const QString &stmt) -> QString {
        int pos = 0;
        while (pos < stmt.size() && stmt[pos].isSpace())
            ++pos;
        QString prefix = stmt.left(pos);
        QString body = stmt.mid(pos);
        while (true) {
            const auto lm = labelRe.match(body);
            if (!lm.hasMatch())
                break;
            prefix += body.left(lm.capturedLength());
            body.remove(0, lm.capturedLength());
        }
        const QString trimmed = body.trimmed();
        if (trimmed.isEmpty())
            return stmt;
        if (dataRe.match(trimmed).hasMatch()) {
            hasDataDirectives = true;
            return stmt;
        }
        const auto im = insnRe.match(trimmed);
        if (!im.hasMatch())
            return stmt;
        const QString mnemonic = im.captured(1);
        const QString op = mnemonic.toLower();
        const QString rest = im.captured(2).trimmed();
        if ((op == "j" || op == "jal") && bareNumRe.match(rest).hasMatch()) {
            bool ok = false;
            qulonglong parsed = 0;
            if (!rest.startsWith('-'))
                parsed = rest.toULongLong(&ok, rest.startsWith("0x", Qt::CaseInsensitive) ? 16 : 10);
            if (ok && parsed >= 0xa0000000ULL && parsed < 0xa0800000ULL)
                parsed -= 0x20000000ULL;
            if (!ok || parsed < 0x80000000ULL || parsed >= 0x80800000ULL || (parsed & 3ULL) != 0)
                throw Error(QString("Direct %1 numeric target must be a word-aligned KSEG0 RAM "
                                    "address (0x80000000..0x807ffffc): %2")
                                .arg(op, rest));
            const quint32 target = quint32(parsed);
            if (((target ^ (address + 4U)) & 0xf0000000U) != 0)
                throw Error(QString("Direct %1 target 0x%2 is outside the 256 MiB jump segment")
                                .arg(op)
                                .arg(target, 8, 16, QChar('0')));
            if (target == 0x80000000U)
                explicitZeroJump = true;
            const QString sym = QString("__lc_abs_%1").arg(target, 8, 16, QChar('0'));
            symbols.insert(sym, target);
            return prefix + mnemonic + " " + sym;
        }
        if (branchOps.contains(op) && !rest.isEmpty()) {
            const qsizetype comma = rest.lastIndexOf(',');
            const QString argPrefix = comma >= 0 ? rest.left(comma + 1) + " " : QString{};
            const QString targetText = (comma >= 0 ? rest.mid(comma + 1) : rest).trimmed();
            const auto rm = rdramHexRe.match(targetText);
            if (rm.hasMatch()) {
                bool ok = false;
                quint32 target = rm.captured(1).toUInt(&ok, 16);
                if (target >= 0xa0000000U && target < 0xa0800000U)
                    target -= 0x20000000U;
                if (!ok || (target & 3U) != 0)
                    throw Error("Branch target RAM address must be word-aligned: " + targetText);
                const qint64 delta = qint64(target) - qint64(address);
                if (std::abs(delta) > 0x24000)
                    throw Error("PC-relative branch target is out of ±128 KiB range; use j/jal "
                                "instead: " +
                                targetText);
                const QString expr =
                    delta >= 0 ? QString("__lc_patch_base + 0x%1").arg(delta, 0, 16)
                               : QString("__lc_patch_base - 0x%1").arg(-delta, 0, 16);
                return prefix + mnemonic + " " + argPrefix + expr;
            }
        }
        return stmt;
    };

    QString text = QString::fromLatin1(rawSource);
    text.replace("\r\n", "\n").replace('\r', '\n');
    QString out, current;
    bool block = false, lineComment = false, inString = false;
    auto flushCode = [&] {
        if (current.isEmpty())
            return;
        QStringList parts = current.split(';');
        for (int i = 0; i < parts.size(); ++i)
            parts[i] = rewriteStatement(parts[i]);
        out += parts.join(';');
        current.clear();
    };
    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar c = text[i];
        const QChar next = i + 1 < text.size() ? text[i + 1] : QChar{};
        if (c == '\n') {
            if (!block && !lineComment && !inString)
                flushCode();
            out += c;
            lineComment = false;
            inString = false;
        } else if (block) {
            out += c;
            if (c == '*' && next == '/') {
                out += next;
                ++i;
                block = false;
            }
        } else if (lineComment) {
            out += c;
        } else if (inString) {
            current += c;
            if (c == '\\' && !next.isNull())
                current += text[++i];
            else if (c == '"')
                inString = false;
        } else if (c == '#' || (c == '/' && next == '/')) {
            flushCode();
            out += c;
            lineComment = true;
        } else if (c == '/' && next == '*') {
            flushCode();
            out += "/*";
            ++i;
            block = true;
        } else {
            current += c;
            if (c == '"')
                inString = true;
        }
    }
    if (!block && !lineComment)
        flushCode();
    return out.toLatin1();
}

void verifyNoAccidentalZeroJumps(const QByteArray &binary, bool explicitZeroJump,
                                 bool hasDataDirectives) {
    if (explicitZeroJump || hasDataDirectives)
        return;
    for (qsizetype i = 0; i + 4 <= binary.size(); i += 4) {
        const quint32 w = u32(binary, i);
        if (w == 0x08000000U || w == 0x0c000000U)
            throw Error("Assembly emitted an unresolved jump to 0x80000000; check jump/call target "
                        "syntax");
    }
}
} // namespace

QByteArray Compiler::assembleOwner(const QByteArray &source, const QString &directory,
                                   const QString &name, quint32 address,
                                   const QMap<QString, quint32> &symbols,
                                   bool preserveInstructionPositions) const {
    if (activity_) activity_("Building " + name, 0, 0);
    QDir dir(directory);
    if (!dir.mkpath("."))
        throw Error("Cannot create assembly build directory");
    auto localSymbols = symbols;
    bool explicitZeroJump = false, hasDataDirectives = false;
    const QByteArray normalizedSource =
        rewriteAssemblySource(source, address, localSymbols, explicitZeroJump, hasDataDirectives);
    auto input = dir.absoluteFilePath(name + ".s"), object = dir.absoluteFilePath(name + ".o");
    auto script = dir.absoluteFilePath(name + ".ld"), elf = dir.absoluteFilePath(name + ".elf");
    auto binary = dir.absoluteFilePath(name + ".bin");
    atomicWrite(input,
                ".set noat\n.set noreorder\n.section .owner,\"ax\"\n.balign 4\n__lc_patch_base:\n" +
                    normalizedSource);
    QStringList arguments = {"-G", "0", "-mips3", "-mabi=32", "-EB", "-o", object, input};
    if (preserveInstructionPositions)
        arguments.prepend("--vr4300mul-off");
    run("mips-kmc-elf-as.exe", arguments, directory);
    QByteArray bindings;
    for (auto it = localSymbols.begin(); it != localSymbols.end(); ++it) {
        if (!QRegularExpression("^[a-zA-Z_][a-zA-Z0-9_]*$").match(it.key()).hasMatch())
            throw Error("Invalid linked assembly symbol name");
        bindings += QString("%1 = 0x%2;\n").arg(it.key()).arg(it.value(), 0, 16).toLatin1();
    }
    atomicWrite(script,
                bindings +
                    QString("FAMILY_LOOKUP = 0x801CF2F0; CHECK_CHANGE = 0x801D2358;\nSECTIONS "
                            "{ .owner 0x%1 : { *(.owner) } .reginfo 0 : { *(.reginfo) } }\n")
                        .arg(address, 0, 16)
                        .toLatin1());
    run("mips-kmc-elf-ld.exe", {"-EB", "-T", script, "-o", elf, object}, directory);
    QStringList extract = {"-O", "binary"};
    for (auto section : {".text", ".data", ".bss", ".reginfo", ".mdebug", ".pdr", ".comment"})
        extract << "--remove-section=" + QString::fromLatin1(section);
    extract << elf << binary;
    run("mips-kmc-elf-objcopy.exe", extract, directory);
    const auto out = readFile(binary);
    if (name.startsWith("lc_user_"))
        verifyNoAccidentalZeroJumps(out, explicitZeroJump, hasDataDirectives);
    return out;
}

CompiledModule Compiler::compileMultiPartModule(
    const QByteArray &source, const QString &directory, const QString &name, quint32 address,
    const QMap<QString, quint32> &dataSectionAddresses, const QMap<QString, QByteArray> &headers,
    const QMap<QString, quint32> &symbols) const {
    if (!QRegularExpression("^[a-zA-Z_][a-zA-Z0-9_]*$").match(name).hasMatch())
        throw Error("Invalid source unit name");
    if (!QDir().mkpath(directory))
        throw Error("Cannot create build directory");
    QDir dir(directory);
    const auto input = dir.absoluteFilePath(name + ".c");
    const auto preprocessed = dir.absoluteFilePath(name + ".i");
    const auto assembly = dir.absoluteFilePath(name + ".compiler.s");
    const auto object = dir.absoluteFilePath(name + ".o");
    const auto script = dir.absoluteFilePath(name + ".ld");
    const auto elfPath = dir.absoluteFilePath(name + ".elf");
    const auto binary = dir.absoluteFilePath(name + ".bin");
    atomicWrite(input, source);
    QTemporaryDir headerDirectory(dir.absoluteFilePath(name + "_headers_XXXXXX"));
    if (!headerDirectory.isValid())
        throw Error("Cannot create source header directory");
    QDir includes(headerDirectory.path());
    for (auto it = headers.begin(); it != headers.end(); ++it) {
        if (!QRegularExpression("^[a-zA-Z_][a-zA-Z0-9_/-]*\\.h$").match(it.key()).hasMatch())
            throw Error("Invalid source header name");
        if (!QDir().mkpath(QFileInfo(includes.absoluteFilePath(it.key())).absolutePath()))
            throw Error("Cannot create source header folder");
        atomicWrite(includes.absoluteFilePath(it.key()), it.value());
    }
    run("cpp.exe",
        {"-P", "-undef", "-nostdinc", "-D__mips=3", "-D__mips__", "-D_MIPSEB", "-D__MIPSEB__",
         "-I-", "-I", includes.absolutePath(), input, preprocessed},
        directory);
    run("cc1.exe",
        {"-quiet", "-O2", "-meb", "-mips3", "-mgp32", "-mfp32", "-G", "0", "-fno-PIC",
         "-mno-abicalls", "-fno-builtin", "-funsigned-char", preprocessed, "-o", assembly},
        directory);
    if (name.startsWith("lc_user_")) {
        const auto listing = QString::fromLatin1(readFile(assembly));
        const QRegularExpression external(
            "\\.(?:include|incbin|macro|irp|irpc|altmacro|mri|rept|appfile|list)(?:\\s|$)",
            QRegularExpression::CaseInsensitiveOption);
        if (external.match(listing).hasMatch() || listing.contains("#APP"))
            throw Error("Use an assembly patch for handwritten instructions. File-reading "
                        "assembler directives are unsupported.");
    }
    run("mips-kmc-elf-as.exe",
        {"-G", "0", "-mips3", "-mabi=32", "-force-n64align", "-EB", "-o", object, assembly},
        directory);
    {
        auto objBytes = readFile(object);
        put32(objBytes, elfSectionHeader(objBytes, ".text") + 32, 4);
        for (auto it = dataSectionAddresses.cbegin(); it != dataSectionAddresses.cend(); ++it) {
            const int secHdr = findElfSectionHeader(objBytes, it.key().toLatin1());
            if (secHdr >= 0) {
                put32(objBytes, secHdr + 8, u32(objBytes, secHdr + 8) | 2U);
                put32(objBytes, secHdr + 32, 4);
            }
        }
        atomicWrite(object, objBytes);
    }
    QByteArray bindings;
    for (auto it = symbols.begin(); it != symbols.end(); ++it) {
        if (!QRegularExpression("^[a-zA-Z_][a-zA-Z0-9_]*$").match(it.key()).hasMatch())
            throw Error("Invalid linked symbol name");
        bindings += QString("%1 = 0x%2;\n").arg(it.key()).arg(it.value(), 0, 16).toLatin1();
    }
    QString extraSections;
    for (auto it = dataSectionAddresses.cbegin(); it != dataSectionAddresses.cend(); ++it) {
        if (it.key() == ".rodata")
            extraSections += QString(" .rodata 0x%1 : { *(.rodata) *(.rdata) *(.lit4) *(.lit8) }")
                                 .arg(it.value(), 0, 16);
        else if (it.key() == ".data")
            extraSections += QString(" .data 0x%1 : { *(.data) *(.sdata) }").arg(it.value(), 0, 16);
        else
            throw Error("Unsupported multi-part C data section: " + it.key());
    }
    const auto linkScript =
        bindings +
        QString("SECTIONS { .text 0x%1 : { *(.text) }%2 .bss : { *(.bss) *(.sbss) *(.scommon) "
                "*(COMMON) } .reginfo 0 : { *(.reginfo) } }\n")
            .arg(address, 0, 16)
            .arg(extraSections)
            .toLatin1();
    atomicWrite(script, linkScript);
    run("mips-kmc-elf-ld.exe", {"-EB", "-m", "elf32bmip", "-T", script, "-o", elfPath, object},
        directory);
    const auto elf = readFile(elfPath);
    CompiledModule result;
    result.address = address;
    result.bytes = elfSectionBytes(elf, ".text");
    atomicWrite(binary, result.bytes);

    const quint32 sectionOffset = u32(elf, 32);
    const auto count = u16(elf, 48), nameIndex = u16(elf, 50);
    auto section = [&](quint32 idx) { return elf.mid(qsizetype(sectionOffset) + idx * 40, 40); };
    auto contents = [&](const QByteArray &hdr) {
        return elf.mid(qsizetype(u32(hdr, 16)), qsizetype(u32(hdr, 20)));
    };
    auto string = [](const QByteArray &table, quint32 off) {
        const auto end = table.indexOf(char(0), off);
        if (off >= quint32(table.size()) || end < 0)
            throw Error("Linked module contains an invalid string offset");
        return table.mid(off, end - off);
    };
    const auto names = contents(section(nameIndex));
    int textIndex = -1;
    for (int idx = 0; idx < count; ++idx) {
        const auto hdr = section(idx);
        const auto label = QString::fromLatin1(string(names, u32(hdr, 0)));
        if (label == ".text") {
            if (u32(hdr, 12) != address)
                throw Error("Linked text address does not match declared placement");
            textIndex = idx;
        } else if (dataSectionAddresses.contains(label)) {
            if (u32(hdr, 20) > 0 && u32(hdr, 12) != dataSectionAddresses.value(label))
                throw Error("Linked " + label + " address does not match declared placement");
            result.dataSections[label] = contents(hdr);
        } else if ((u32(hdr, 8) & 2) && u32(hdr, 20) && label != ".reginfo") {
            throw Error("Code module requires a separate runtime data allocation: " + label +
                        " (use allocation:\"expansionPak\" for new mutable state or unowned tables)");
        }
    }
    for (auto it = dataSectionAddresses.cbegin(); it != dataSectionAddresses.cend(); ++it)
        if (!result.dataSections.contains(it.key()))
            result.dataSections[it.key()] = QByteArray{};
    if (textIndex < 0 || result.bytes.isEmpty())
        throw Error("Missing or invalid linked text allocation");

    for (int idx = 0; idx < count; ++idx) {
        const auto hdr = section(idx);
        if (u32(hdr, 4) != 2)
            continue;
        const auto table = contents(hdr), labels = contents(section(u32(hdr, 24)));
        for (qsizetype off = 0; off + 16 <= table.size(); off += 16) {
            const auto info = u8(table, off + 12);
            if ((info & 15) != 2)
                continue;
            const auto symName = QString::fromLatin1(string(labels, u32(table, off)));
            const auto value = u32(table, off + 4), size = u32(table, off + 8);
            if (u16(table, off + 14) != textIndex || value < address ||
                quint64(value) >= quint64(address) + result.bytes.size() || (value & 3) || !size ||
                size > quint64(address) + result.bytes.size() - value || symName.isEmpty() ||
                result.entries.contains(symName))
                throw Error("Invalid exported module function: " + symName);
            result.functionExtent = std::max(result.functionExtent, value - address + size);
            if ((info >> 4) == 1) {
                result.entries[symName] = value;
                result.symbols[symName] = value;
            }
        }
    }
    if (result.entries.isEmpty())
        throw Error("Compiled module has no exported functions: " + name);
    result.addressReferences = readMipsAddressReferences(readFile(object), result, symbols);
    return result;
}

CompiledModule Compiler::compileExpansionModule(
    const QByteArray &source, const QString &directory, const QString &name, quint32 address,
    bool assemblyInput, const QMap<QString, QByteArray> &headers,
    const QMap<QString, quint32> &symbols) const {
    if (!QRegularExpression("^[a-zA-Z_][a-zA-Z0-9_]*$").match(name).hasMatch())
        throw Error("Invalid source unit name");
    if (!QDir().mkpath(directory))
        throw Error("Cannot create Expansion Pak build directory");
    QDir dir(directory);
    const auto object = dir.absoluteFilePath(name + ".o");
    const auto script = dir.absoluteFilePath(name + ".ld");
    const auto elfPath = dir.absoluteFilePath(name + ".elf");
    const auto binary = dir.absoluteFilePath(name + ".bin");

    auto localSymbols = symbols;
    bool explicitZeroJump = false, hasDataDirectives = false;
    if (assemblyInput) {
        const auto input = dir.absoluteFilePath(name + ".s");
        const QByteArray normalized =
            rewriteAssemblySource(source, address, localSymbols, explicitZeroJump, hasDataDirectives);
        atomicWrite(input,
                    ".set noat\n.set noreorder\n.text\n.balign 4\n__lc_patch_base:\n" + normalized);
        run("mips-kmc-elf-as.exe",
            {"--vr4300mul-off", "-G", "0", "-mips3", "-mabi=32", "-EB", "-o", object, input},
            directory);
    } else {
        const auto input = dir.absoluteFilePath(name + ".c");
        const auto preprocessed = dir.absoluteFilePath(name + ".i");
        const auto assembly = dir.absoluteFilePath(name + ".compiler.s");
        atomicWrite(input, source);
        QTemporaryDir headerDirectory(dir.absoluteFilePath(name + "_headers_XXXXXX"));
        if (!headerDirectory.isValid())
            throw Error("Cannot create source header directory");
        QDir includes(headerDirectory.path());
        for (auto it = headers.begin(); it != headers.end(); ++it) {
            if (!QRegularExpression("^[a-zA-Z_][a-zA-Z0-9_/-]*\\.h$").match(it.key()).hasMatch())
                throw Error("Invalid source header name");
            if (!QDir().mkpath(QFileInfo(includes.absoluteFilePath(it.key())).absolutePath()))
                throw Error("Cannot create source header folder");
            atomicWrite(includes.absoluteFilePath(it.key()), it.value());
        }
        run("cpp.exe",
            {"-P", "-undef", "-nostdinc", "-D__mips=3", "-D__mips__", "-D_MIPSEB", "-D__MIPSEB__",
             "-I-", "-I", includes.absolutePath(), input, preprocessed},
            directory);
        run("cc1.exe",
            {"-quiet", "-O2", "-meb", "-mips3", "-mgp32", "-mfp32", "-G", "0", "-fno-PIC",
             "-mno-abicalls", "-fno-builtin", "-funsigned-char", preprocessed, "-o", assembly},
            directory);
        const auto listing = QString::fromLatin1(readFile(assembly));
        const QRegularExpression external(
            "\\.(?:include|incbin|macro|irp|irpc|altmacro|mri|rept|appfile|list)(?:\\s|$)",
            QRegularExpression::CaseInsensitiveOption);
        if (external.match(listing).hasMatch() || listing.contains("#APP"))
            throw Error("Use an assembly patch for handwritten instructions. File-reading "
                        "assembler directives are unsupported.");
        run("mips-kmc-elf-as.exe",
            {"-G", "0", "-mips3", "-mabi=32", "-force-n64align", "-EB", "-o", object, assembly},
            directory);
    }

    QByteArray bindings;
    for (auto it = localSymbols.begin(); it != localSymbols.end(); ++it) {
        if (!QRegularExpression("^[a-zA-Z_][a-zA-Z0-9_]*$").match(it.key()).hasMatch())
            throw Error("Invalid linked symbol name");
        bindings += QString("%1 = 0x%2;\n").arg(it.key()).arg(it.value(), 0, 16).toLatin1();
    }
    const auto linkScript =
        bindings +
        QString("FAMILY_LOOKUP = 0x801CF2F0; CHECK_CHANGE = 0x801D2358;\n"
                "SECTIONS {\n"
                "  .text 0x%1 : {\n"
                "    *(.text)\n"
                "    . = ALIGN(4);\n"
                "    *(.rodata) *(.rdata) *(.lit4) *(.lit8)\n"
                "    . = ALIGN(4);\n"
                "    *(.data) *(.sdata)\n"
                "    . = ALIGN(16);\n"
                "  }\n"
                "  .bss : {\n"
                "    *(.bss) *(.sbss) *(.scommon) *(COMMON)\n"
                "    . = ALIGN(16);\n"
                "  }\n"
                "  .reginfo 0 : { *(.reginfo) }\n"
                "}\n")
            .arg(address, 0, 16)
            .toLatin1();
    atomicWrite(script, linkScript);
    run("mips-kmc-elf-ld.exe", {"-EB", "-m", "elf32bmip", "-T", script, "-o", elfPath, object},
        directory);
    run("mips-kmc-elf-objcopy.exe",
        {"-O", "binary", "--remove-section=.bss", "--remove-section=.reginfo",
         "--remove-section=.mdebug", "--remove-section=.pdr", "--remove-section=.comment", elfPath,
         binary},
        directory);

    CompiledModule result;
    result.address = address;
    result.bytes = readFile(binary);
    if (assemblyInput)
        verifyNoAccidentalZeroJumps(result.bytes, explicitZeroJump, hasDataDirectives);
    while (result.bytes.size() % 16)
        result.bytes.append(char(0));
    if (result.bytes.isEmpty())
        throw Error("Expansion Pak module produced an empty binary: " + name);
    result.functionExtent = quint32(result.bytes.size());

    const auto elf = readFile(elfPath);
    const quint32 sectionOffset = u32(elf, 32);
    const auto count = u16(elf, 48), nameIndex = u16(elf, 50);
    auto section = [&](quint32 idx) { return elf.mid(qsizetype(sectionOffset) + idx * 40, 40); };
    auto contents = [&](const QByteArray &hdr) {
        return elf.mid(qsizetype(u32(hdr, 16)), qsizetype(u32(hdr, 20)));
    };
    auto string = [](const QByteArray &table, quint32 off) {
        const auto end = table.indexOf(char(0), off);
        if (off >= quint32(table.size()) || end < 0)
            throw Error("Linked Expansion Pak module contains an invalid string offset");
        return table.mid(off, end - off);
    };
    const auto names = contents(section(nameIndex));
    for (int idx = 0; idx < count; ++idx) {
        const auto hdr = section(idx);
        const auto label = QString::fromLatin1(string(names, u32(hdr, 0)));
        if (label == ".bss" && u32(hdr, 20) > 0) {
            const quint32 bssStart = u32(hdr, 12);
            const quint32 bssEnd = (bssStart + u32(hdr, 20) + 15U) & ~15U;
            const quint32 loadEnd = address + quint32(result.bytes.size());
            if (bssStart < loadEnd)
                throw Error("Expansion Pak .bss overlaps initialized image");
            result.bssBytes = bssEnd - loadEnd;
        }
    }
    const quint32 totalEnd = address + quint32(result.bytes.size()) + result.bssBytes;
    if (address < UserExtensionPlacement::ramBase || totalEnd > UserExtensionPlacement::ramEnd)
        throw Error("Expansion Pak module exceeds the 0x80500000..0x807dffff User Expansion Pak arena");

    for (int idx = 0; idx < count; ++idx) {
        const auto hdr = section(idx);
        if (u32(hdr, 4) != 2)
            continue;
        const auto table = contents(hdr), labels = contents(section(u32(hdr, 24)));
        for (qsizetype off = 0; off + 16 <= table.size(); off += 16) {
            const auto info = u8(table, off + 12);
            const auto bind = info >> 4, type = info & 15;
            const auto shndx = u16(table, off + 14);
            if (bind != 1 || shndx == 0 || shndx >= 0xff00)
                continue;
            const auto symName = QString::fromLatin1(string(labels, u32(table, off)));
            if (symName.isEmpty() || symName.startsWith("__lc_"))
                continue;
            const quint32 value = u32(table, off + 4);
            if (value < address || value >= totalEnd)
                continue;
            result.symbols[symName] = value;
            if (type == 2 ||
                (assemblyInput && type == 0 && value < address + quint32(result.bytes.size()) &&
                 (value & 3U) == 0)) {
                result.entries[symName] = value;
            }
        }
    }
    if (result.symbols.isEmpty())
        throw Error("Expansion Pak module exports no public functions or global symbols: " + name);
    return result;
}
static void rebuildPromotion(const Project &p, const Compiler &compiler, const QString &directory,
                             QByteArray &image, QStringList &report) {
    if (!p.promotion() || !p.promotion()->modified())
        return;
    const auto &promotion = *p.promotion();
    if (promotion.classCount() != 81)
        throw Error("Expanded promotion data must use the coordinated class runtime builder");
    bool family = promotion.expanded || promotion.directGates ||
                  promotion.families != promotion.originalFamilies ||
                  encodeLzss(promotion.gates).size() > promotion.retailResource.capacity;
    if (family) {
        const auto &bytes = p.rom().bytes();
        if (!promotion.expanded) {
            auto free = bytes.mid(0x27d0000, 65536);
            if (free.size() != 65536 ||
                std::any_of(free.begin(), free.end(), [](char c) { return quint8(c) != 255; }))
                throw Error("Promotion rebuild allocation is occupied");
        }
        const auto legacy = bytes.mid(0x27b0800, 1024);
        if (!promotion.directGates &&
            std::any_of(legacy.begin(), legacy.end(), [](char c) { return quint8(c) != 255; }))
            throw Error("Legacy promotion allocation needs migration before this export");
        if (promotion.directGates)
            image.replace(0x27b0800, 1024, QByteArray(1024, char(-1)));
        auto compiled =
            compiler.compileData(promotion.decodedFamilies(), directory, "class_families");
        image.replace(0x27d0000, 65536, promotion.familyContainer(compiled));
        const auto owners = promotionOwners()["owners"].toArray();
        const auto classPlacement = ClassPlacement::read(p.rom());
        const QMap<int, QByteArray> replacements = {{0xc38c0, "bne $v1, $v0, .+32"},
                                                    {0xc3a88, "bne $v1, $v0, .+32"},
                                                    {0xcce00, "move $v0, $v1"}};
        for (auto v : owners) {
            auto owner = v.toObject();
            auto start = owner["start"].toInt(), size = owner["size"].toInt();
            auto original = bytes.mid(start, size);
            if (classPlacement)
                original = classPlacement->canonicalReferences(original, start);
            auto hash = QString::fromLatin1(sha256(canonicalArtOwner(original,start)));
            if (hash != owner["retailSha256"].toString() &&
                hash != owner["familySha256"].toString() &&
                !(owner.contains("cSourceSha256") && hash == owner["cSourceSha256"].toString()) &&
                !(promotion.directGates && owner.contains("directGateSha256") &&
                  hash == owner["directGateSha256"].toString()))
                throw Error("Promotion source owner was modified: " + owner["name"].toString());
            QByteArray source, built;
            auto expected = owner["familySha256"].toString().toLatin1();
            if (owner.contains("cFragment")) {
                const auto blockStart = owner["fragmentStart"].toInt();
                const auto blockEnd = owner["fragmentEnd"].toInt();
                if (blockStart < start || blockEnd > start + size || blockEnd <= blockStart + 16)
                    throw Error("Invalid promotion source fragment allocation");
                const quint32 entryAddress = quint32(blockStart + 16) + 0x801135a0u;
                QMap<QString, quint32> symbols;
                const auto bindings = owner["symbols"].toObject();
                for (auto it = bindings.begin(); it != bindings.end(); ++it)
                    symbols.insert(it.key(), quint32(it.value().toDouble()));
                auto fragment = compiler.compile(
                    readFile(":/game/promotion/" + owner["cFragment"].toString()), directory,
                    owner["name"].toString() + "_rows", entryAddress, ".text",
                    {{"class_menu_config.h", readFile(":/game/promotion/class_menu_config.h")}},
                    symbols);
                if (fragment.size() > blockEnd - blockStart - 16)
                    throw Error("Compiled class renderer exceeds its existing allocation");
                auto entry = compiler.assembleOwner(
                    readFile(":/game/promotion/" + owner["fragmentEntry"].toString()), directory,
                    owner["name"].toString() + "_entry", quint32(blockStart) + 0x801135a0u,
                    {{"CLASS_RENDER_ROWS", entryAddress},
                     {"CLASS_RENDER_CONTINUE", quint32(blockEnd) + 0x801135a0u}});
                if (entry.size() != 16)
                    throw Error("Unexpected class renderer entry size");
                entry += fragment;
                entry.append(QByteArray(blockEnd - blockStart - entry.size(), 0));
                built = original;
                built.replace(blockStart - start, entry.size(), entry);
                const auto styleStart = owner["styleStart"].toInt();
                const auto styleSize = owner["styleSize"].toInt();
                if (styleStart < start || styleSize <= 0 || styleStart + styleSize > start + size)
                    throw Error("Invalid class drawing source allocation");
                const auto style = compiler.assembleOwner(
                    "WIDE_CLASSES = 0\n" +
                        readFile(":/game/promotion/" + owner["styleSource"].toString()),
                    directory, owner["name"].toString() + "_style",
                    quint32(styleStart) + 0x801135a0u,
                    {{"CLASS_DRAW_STYLE", 0x8019b5c4u}, {"DRAW_CLASS_SPRITE", 0x801ba900u}});
                if (style.size() != styleSize)
                    throw Error("Unexpected class drawing source size");
                built.replace(styleStart - start, styleSize, style);
                expected = owner["cSourceSha256"].toString().toLatin1();
            } else if (owner.contains("cSource")) {
                QMap<QString, quint32> symbols;
                const auto bindings = owner["symbols"].toObject();
                for (auto it = bindings.begin(); it != bindings.end(); ++it)
                    symbols.insert(it.key(), quint32(it.value().toDouble()));
                const auto module = compiler.compileModule(
                    readFile(":/game/promotion/" + owner["cSource"].toString()), directory,
                    owner["name"].toString(), quint32(start) + 0x801135a0u,
                    {{"class_menu_config.h", readFile(":/game/promotion/class_menu_config.h")}},
                    symbols);
                // Some accepted owners include the next routine's split entry.
                // Keep that authenticated suffix outside the C allocation.
                const auto extent = owner.value("cExtent").toInt(size);
                if (extent <= 0 || extent > size || (extent & 3))
                    throw Error("Invalid C function allocation within its runtime owner");
                built = module.fitOwner(extent) + original.sliced(extent);
                expected = owner["cSourceSha256"].toString().toLatin1();
            } else if (owner["acceptedC"].toBool()) {
                built = compiler.compileAcceptedOwner(start, directory, owner["name"].toString() + "_accepted");
                for (auto it = replacements.begin(); it != replacements.end(); ++it) {
                    if (it.key() < start || it.key() >= start + size) continue;
                    const auto patch = compiler.assembleOwner(it.value(), directory, "family_compare",
                                                              quint32(it.key()) + 0x801135a0u);
                    if (patch.size() != 4) throw Error("Family comparison exceeds one instruction");
                    built.replace(it.key() - start, 4, patch);
                }
                if (owner.contains("keySite")) {
                    const quint32 keySite = quint32(owner["keySite"].toInt());
                    if (keySite < quint32(start) || keySite + 8 > quint32(start + size))
                        throw Error("Invalid promotion keySite offset");
                    const auto keyPatch = compiler.assembleOwner(
                        "lui $a0, 0x0223\nori $a0, $a0, 0xbd80\n", directory,
                        owner["name"].toString() + "_key_site", keySite + 0x801135a0u);
                    if (keyPatch.size() != 8)
                        throw Error("Promotion key patch exceeds two instructions");
                    built.replace(int(keySite) - start, 8, keyPatch);
                }
            } else
                for (int offset = 0; offset < size; offset += 4) {
                    auto site = start + offset;
                    if (replacements.contains(site))
                        source += replacements[site];
                    else if (owner.contains("keySite") && site == owner["keySite"].toInt())
                        source += "lui $a0, 0x0223";
                    else if (owner.contains("keySite") && site == owner["keySite"].toInt() + 4)
                        source += "ori $a0, $a0, 0xbd80";
                    else
                        source += ".word 0x" + QByteArray::number(u32(original, offset), 16);
                    source += '\n';
                }
            if (built.isEmpty())
                built = compiler.assembleOwner(source, directory, owner["name"].toString(),
                                               quint32(start) + 0x801135a0u);
            qsizetype fragmentEnd = 0;
            for (const auto &value : owner["assemblyFragments"].toArray()) {
                const auto fragment = value.toObject();
                const auto offset = fragment["offset"].toInt(-1);
                const auto length = fragment["size"].toInt();
                if (offset < fragmentEnd || length <= 0 || offset + length > built.size() ||
                    ((offset | length) & 3))
                    throw Error("Invalid or overlapping maintained assembly fragment");
                const auto code = compiler.assembleOwner(
                    readFile(":/game/promotion/" + fragment["source"].toString()), directory,
                    owner["name"].toString() + "_fragment_" + QString::number(offset),
                    quint32(start + offset) + 0x801135a0u);
                if (code.size() != length)
                    throw Error("Assembly fragment exceeds its instruction allocation");
                built.replace(offset, length, code);
                fragmentEnd = offset + length;
            }
            if (built.size() != size || sha256(canonicalArtOwner(built,start)) != expected)
                throw Error("Compiled promotion owner differs from validated source: " +
                            owner["name"].toString());
            if (classPlacement)
                built = classPlacement->placedReferences(built, start);
            image.replace(start, size, built);
        }
        report << QString("Compiled promotion data, menu, selection, discovery and "
                                 "class-row C; rebuilt %1 "
                                 "complete runtime owners within their original extents")
                             .arg(owners.size());
    } else if (promotion.gates != promotion.originalGates) {
        auto compiled = compiler.compileData(promotion.gates, directory, "promotion_gates");
        auto container = promotion.retailResource.container(compiled);
        image.replace(promotion.retailResource.romOffset, container.size(), container);
        report << "Compiled promotion requirements into the retail resource";
    }
    if (promotion.masks != promotion.originalMasks || promotion.flags != promotion.originalFlags) {
        auto data = p.rom().bytes().mid(0xdbd2c, 162);
        for (int i = 0; i < 81; ++i) {
            data[i * 2 + 1] = promotion.masks[i];
            data[i * 2] = char((quint8(data[i * 2]) & 15) | quint8(promotion.flags[i]));
        }
        auto compiled = compiler.compileData(data, directory, "promotion_compatibility");
        image.replace(0xdbd2c, compiled.size(), compiled);
        if (!family) {
            const auto classPlacement = ClassPlacement::read(p.rom());
            for (const auto &value : promotionOwners()["owners"].toArray()) {
                const auto owner = value.toObject();
                const auto start = owner["start"].toInt(), size = owner["size"].toInt();
                if (!(owner["onMaskEdit"].toBool() && promotion.masks != promotion.originalMasks) &&
                    !(owner["onFlagsEdit"].toBool() && promotion.flags != promotion.originalFlags))
                    continue;
                auto prior = p.rom().bytes().mid(start, size);
                if (classPlacement)
                    prior = classPlacement->canonicalReferences(prior, start);
                const auto priorHash = QString::fromLatin1(sha256(prior));
                if (priorHash != owner["retailSha256"].toString() &&
                    priorHash != owner["cSourceSha256"].toString())
                    throw Error("Class-line reader was modified: " + owner["name"].toString());
                QMap<QString, quint32> symbols;
                const auto bindings = owner["symbols"].toObject();
                for (auto it = bindings.begin(); it != bindings.end(); ++it)
                    symbols.insert(it.key(), quint32(it.value().toDouble()));
                const auto module = compiler.compileModule(
                    readFile(":/game/promotion/" + owner["cSource"].toString()), directory,
                    owner["name"].toString(), quint32(start) + 0x801135a0u,
                    {{"class_menu_config.h", readFile(":/game/promotion/class_menu_config.h")}},
                    symbols);
                auto reader = module.fitOwner(size);
                if (sha256(reader) != owner["cSourceSha256"].toString().toLatin1())
                    throw Error("Compiled class-line reader differs from validated source");
                if (classPlacement)
                    reader = classPlacement->placedReferences(reader, start);
                image.replace(start, size, reader);
            }
            report << "Compiled class-line data and its affected C readers";
        }
    }
}
namespace {
class BuildReporter {
  public:
    BuildReporter(const BuildProgressCallback &callback, const QStringList &report)
        : callback_(callback), report_(report) {}
    void stage(int index, const QString &title) {
        activity({}); // Deliver the previous stage's remaining report first.
        state_ = {index, title, {}, {}};
        send({title});
    }
    void activity(const QString &text, int completed = 0, int total = 0) {
        QStringList messages;
        while (reported_ < report_.size()) messages << report_[reported_++];
        if (!text.isEmpty()) {
            if (state_.activity != text || (total > 0 && completed == 0)) messages << text;
            state_.activity = text;
            state_.completed = completed;
            state_.total = total;
        }
        if (!messages.isEmpty() || !text.isEmpty()) send(messages);
    }
    void verified() {
        activity({});
        state_.activity = "ROM checks passed";
        state_.completed = state_.total = 1;
        send({state_.activity});
    }
  private:
    void send(const QStringList &messages) {
        if (!callback_) return;
        state_.messages = messages;
        callback_(state_);
    }
    const BuildProgressCallback &callback_;
    const QStringList &report_;
    qsizetype reported_ = 0;
    BuildProgress state_;
};
}
BuildResult rebuild(const Project &input, const QString &toolsRoot, const QString &directory,
                    const BuildProgressCallback &progress, QJsonArray *moduleInventory, QJsonArray *stepInventory) {
    BuildResult result{input.rom().bytes(), {}};
    BuildReporter reporter(progress, result.report);
    reporter.stage(0, "Preparing project");
    auto p = input;
    p.validateItemReferences();
    Compiler compiler(toolsRoot, [&](const QString &text, int completed, int total) {
        reporter.activity(text, completed, total);
    });
    compiler.authenticate();
    compiler.collectModuleInventory(moduleInventory);
    compiler.setProjectModules(p.codePatches());
    ExportPlan exportPlan(p.rom().bytes());
    exportPlan.restore("remove-weapon-types", [&](QByteArray &image) {
        image=removeWeaponTypes(Rom::fromBytes(image),compiler,directory);
    });
    const auto priorItemTrees=ConsumableTreePlacement::read(p.rom());
    if(priorItemTrees) p.loadConsumableEffects();
    exportPlan.restore("remove-item-trees", [&](QByteArray &image) {
        if(priorItemTrees) image=priorItemTrees->remove(Rom::fromBytes(image));
    });
    const auto priorAttacks = AttackPlacement::read(p.rom());
    if (priorAttacks) p.loadAttacks();
    const bool relocateAttacks = p.attacks() && (p.attacks()->modified() || priorAttacks.has_value());
    exportPlan.restore("remove-attack-references", [&](QByteArray &image) {
        image=removeAttackReferences(Rom::fromBytes(image));
    });
    const auto priorUserExt = UserExtensionPlacement::read(p.rom());
    exportPlan.restore("remove-user-extension", [&](QByteArray &image) {
        if (priorUserExt)
            image = UserExtensionPlacement::remove(Rom::fromBytes(image));
    });
    const bool hasUserExt = hasEnabledExpansionPakPatches(p.codePatches());
    if (hasUserExt && p.rom().revision() != 0)
        throw Error("User Expansion Pak modules require a US Rev 0 ROM");
    const bool expandedArmies=p.expandedArmies();
    std::optional<CapacityRuntimeBuild> capacityRuntime;
    const auto deploymentRules=p.tools()?p.tools()->gameRules():GameRules::load(p.rom());
    if (!p.consumableEffects() && !p.rom().revision()) {
        try {
            if (ConsumableEffects::load(p.rom()).needsCBuild()) p.loadConsumableEffects();
        } catch (const Error &) {
            // An unrelated mod's unknown consumable implementation stays intact.
            // Explicit editing still requires the normal complete-owner check.
        }
    }
    if (!p.tools() && p.rom().revision() == 0 &&
        (!deploymentRules.builds().isEmpty() || ChaosCounter::load(p.rom()).enabled()))
        p.loadTools(); // Upgrade recognized C-backed adapters even if Tools was never opened.
    if(deploymentRules.value("deploymentLimit")>20)
        throw Error("At most 20 player squads may be deployed. Set Maximum deployed squads to 20 or less in Tools before exporting; all 30 organized squads remain saved.");
    if(p.rom().revision()==0)p.loadAnimationOverrides();
    for (const auto &r : p.records(Table::Classes))
        if (r.original.size() == r.bytes.size() &&
            (r.original[ClassData::unitSizeOffset] != r.bytes[ClassData::unitSizeOffset] ||
             r.original[ClassData::itemCapacityOffset] != r.bytes[ClassData::itemCapacityOffset])) {
            p.loadScenarios();
            break;
        }
    if (p.scenarios())
        p.scenarios()->validateForExport(p.classData());
    if (p.rom().revision() == 0) {
        QVector<int> changedLanes;
        for (const auto &row : p.records(Table::Classes))
            if ((u8(row.bytes, ClassData::unitSizeOffset) == 2) !=
                (u8(row.original, ClassData::unitSizeOffset) == 2))
                changedLanes.append(row.id);
        if (!changedLanes.isEmpty()) {
            p.loadArmyArtwork();
            const auto classes = p.classData();
            for (const auto id : changedLanes) {
                const auto &asset = classes.entries()[id];
                const auto lane = ArmyArtwork::classLane(asset),
                           model = ArmyArtwork::classModel(asset);
                for (int side = 0; side < 2; ++side)
                    if (!p.armyArtwork()->present(lane * 2 + side, model))
                        throw Error(
                            QString("Class %1's new unit size selects a missing %2 Army model "
                                    "0x%3; assign a compatible model or create that plane")
                                .arg(id)
                                .arg(side ? "player-facing" : "front-facing")
                                .arg(model, 2, 16, QChar('0')));
            }
        }
    }
    if (p.rom().revision() == 0) {
        bool zeroPriceEdited = false;
        for (const auto &row : p.records(Table::Items))
            if (row.id > 0 && row.id != 250 && row.bytes != row.original &&
                u16(row.bytes, 8) == 0)
                zeroPriceEdited = true;
        for (const auto &row : p.records(Table::Consumables))
            if (row.id > 0 && row.bytes != row.original && u16(row.bytes, 6) == 0)
                zeroPriceEdited = true;
        if (p.shops() || zeroPriceEdited) {
            const auto shops = p.shops() ? *p.shops() : Shops::load(p.rom());
            for (int shopId = 1; shopId < shops.size(); ++shopId) {
                if (p.contentDeleted("shops", shopId)) continue;
                const auto &stock = shops.stock(shopId);
                for (const auto itemId : stock.equipment) {
                    if (itemId == 250 || itemId >= p.records(Table::Items).size()) continue;
                    if (u16(p.record(Table::Items, itemId).bytes, 8) == 0)
                        throw Error(QString("Shop %1 stocks %2 (Item %3) with a 0 Goth price, "
                                            "which crashes the game in shops. Set a positive "
                                            "price in Items or remove it from the shop.")
                                        .arg(shopId)
                                        .arg(p.record(Table::Items, itemId).name.simplified())
                                        .arg(itemId));
                }
                for (const auto itemId : stock.consumables) {
                    if (itemId >= p.records(Table::Consumables).size()) continue;
                    if (u16(p.record(Table::Consumables, itemId).bytes, 6) == 0)
                        throw Error(QString("Shop %1 stocks %2 (Consumable %3) with a 0 Goth "
                                            "price, which crashes the game in shops. Set a "
                                            "positive price in Consumables or remove it from "
                                            "the shop.")
                                        .arg(shopId)
                                        .arg(p.record(Table::Consumables, itemId).name.simplified())
                                        .arg(itemId));
                }
            }
        }
    }
    const auto priorClassPlacement = ClassPlacement::read(p.rom());
    if (p.rom().bytes().mid(AnimationSequences::descriptorOffset, 8) == "LC05ASEQ" ||
        p.rom().bytes().mid(BodyVisualPolicyImage::descriptorOffset, 8) == "LC05VPOL")
        p.loadAnimationRoutes();
    const bool wideIdleHeight = poseHeightRuntimeAddress(p.rom(), priorClassPlacement) ||
        (p.animationSequences() && p.animationSequences()->requiresBodyHeightRuntime());
    const auto priorShopPlacement = ShopPlacement::read(p.rom());
    const auto priorCustom = CustomPlacement::read(p.rom());
    if (priorCustom)
        p.loadEncounters();
    const bool customSquads = p.encounters() && (p.encounters()->customSquads().hasProfiles() || p.encounters()->slotsPerPool() > 10);
    if (customSquads)
        p.encounters()->customSquads().validateFormations(p.classData());
    exportPlan.restore("remove-custom-encounters", [&](QByteArray &image) {
        if(priorCustom) image=removeCustomInstallation(Rom::fromBytes(image),*priorCustom,compiler,directory);
    });
    if (priorShopPlacement && priorShopPlacement->version < 4)
        p.loadShops();
    if (p.rom().revision() == 0 &&
        p.rom().bytes().mid(CategoryIcons::descriptorOffset, 8) == "LC05CATS")
        p.loadCategoryIcons();
    const bool familyTabs = p.categoryIcons() && (p.categoryIcons()->hasFamilyTabs() ||
                                                  p.categoryIcons()->hasTabRuntime());
    if (familyTabs) {
        p.loadPromotion();
        auto promotion = *p.promotion();
        promotion.growToClassCount(p.records(Table::Classes).size());
        p.setPromotion(promotion.json());
        p.categoryIcons()->validateFamilies(*p.promotion());
    }
    const bool expandedClasses =
        p.records(Table::Classes).size() > 165 ||
        (p.promotion() && p.promotion()->classCount() != 81) ||
        (priorClassPlacement && !priorClassPlacement->runtimeInventory.isEmpty());
    if (expandedClasses) {
        p.loadPromotion();
        p.loadTexts();
        if (p.promotion()->classCount() != p.records(Table::Classes).size() ||
            p.textBanks()["classes"].entries.size() != p.records(Table::Classes).size() + 60)
            throw Error("Expanded class records, promotion data and descriptions must have "
                        "matching counts");
    }
    const bool avatarEdits = p.avatarArtwork() && p.avatarArtwork()->modified();
    const bool armyRoutes = p.armyArtwork() && !p.armyArtwork()->routes().isEmpty();
    if (armyRoutes)
        p.armyArtwork()->validateRoutes(p.classData());
    const bool relocateItems =
        p.itemNamesModified() || (priorClassPlacement && priorClassPlacement->layout.items);
    std::optional<ItemData> itemData;
    if (relocateItems) {
        itemData = p.itemData();
        p.loadTexts();
        p.loadIconArtwork();
        p.loadAnimationRoutes();
        const int count = int(itemData->entries().size());
        if (p.textBanks()["items"].entries.size() != count ||
            p.iconArtwork()->equipmentCount() != count - 1 ||
            p.animationRoutes()->section(2).size() < count)
            throw Error("Item records, descriptions, icons and weapon appearances must have "
                        "matching counts");
    }
    const auto affinity = p.tools() ? p.tools()->leaderAffinity() : LeaderAffinity::load(p.rom());
    const bool relocateAffinity = affinity.modified() || affinity.extended();
    if (relocateAffinity) affinity.validateClasses(int(p.records(Table::Classes).size()));
    const auto priorGateAddress = u32(p.rom().bytes(), 0x66654);
    const bool priorEventGates = priorClassPlacement &&
        priorGateAddress >= priorClassPlacement->residentAddress + 8 &&
        quint64(priorGateAddress) < quint64(priorClassPlacement->residentAddress) + priorClassPlacement->residentBytes &&
        p.rom().bytes().mid(priorGateAddress - ClassPlacement::residentDelta - 8, 8) == QByteArray("LCGATE01", 8);
    if (priorEventGates) p.loadSceneEvents();
    const quint32 priorCampaignBridge=p.rom().revision()?0:u32(p.rom().bytes(),0x66658);
    const bool priorCampaign=priorClassPlacement && priorCampaignBridge>=priorClassPlacement->layout.indexBase+8 &&
        priorCampaignBridge<priorClassPlacement->layout.end &&
        p.rom().bytes().mid(priorClassPlacement->dataRomOffset+priorCampaignBridge-priorClassPlacement->layout.indexBase-8,8)=="LCSTART1";
    if(priorCampaign)p.loadSceneEvents();
    const auto campaignStart=prepareNewCampaign(p);
    quint32 campaignBridge=0;
    const bool retailEventGates = p.sceneEvents() && RetailEventGate::needsRuntime(p.sceneEvents()->flagEdits());
    quint32 eventGateBridge = 0;
    const bool priorSceneLogic=hasSceneLogicRuntime(p.rom());
    if(priorSceneLogic){p.loadScenePrograms();p.loadSceneEvents();}
    const bool sceneLogic=needsSceneLogic(p);
    quint32 sceneLogicEntry=0;
    const bool customStoryFlags = sceneLogic || (p.sceneEvents() && p.sceneEvents()->hasCustomFlags()) ||
        (priorClassPlacement && priorClassPlacement->layout.customFlags);
    // The battlefield panel has independent retail constants for Heal Leaf and Heal Seed.
    const auto &itemEffects = p.consumableEffects();
    const bool itemTrees = itemEffects &&
        (itemEffects->hasTrees() || itemEffects->hasVisuals() ||
         itemEffects->models()["healLeaf"].toObject()["magnitude"].toInt() != 100 ||
         itemEffects->models()["healSeed"].toObject()["magnitude"].toInt() != 300);
    // An imported project can remove scenario metadata while the opened ROM
    // still owns private map assets. Keep their native loaders and model table
    // valid when rebuilding another resident feature or removing its last hook.
    const bool privateBattlefields = p.rom().bytes().mid(BattlefieldClone::descriptorOffset, 8) == "LC08FLDS";
    const auto battlefieldModels = p.scenarioBattlefields().isEmpty() && !privateBattlefields
                                       ? QByteArray{} : BattlefieldClone::modelTable(p.rom());
    quint32 battlefieldModelAddress = 0;
    const auto missionTables = MissionTables::runtimeData(p.rom());
    quint32 missionTableAddress = 0;
    std::optional<MissionRuntimeBuild> missionRuntime;
    const bool customMissionVictory = !p.scenarioBattlefields().isEmpty();
    const bool needsMissionRuntime = customMissionVictory || (p.sceneEvents() && p.sceneEvents()->hasMissionCompletion());
    std::optional<MovementPlacement> movementPlacement;
    std::optional<CursorBoundary> cursorBoundary;
    std::optional<MovementInput> movementInput;
    QSet<int> cursorBoundaryKeys;
    if (!p.rom().revision()) {
        if (const auto installed = CursorBoundary::read(p.runtimeRom()))
            cursorBoundaryKeys = installed->keys;
        if (p.mapEdits()) {
            const auto maps = p.mapEdits()->json()["maps"].toObject();
            for (int key = 1; key < MissionTables::keyCount; ++key) {
                if (key == 39 || !MissionTables::hasScenario(p.rom(), key)) continue;
                const int model = u8(MissionTables::row(p.rom(), MissionTables::Scenario, key), 3);
                if (maps[QString::number(model)].toObject().contains("boundary"))
                    cursorBoundaryKeys.insert(key);
            }
        }
    }
    bool movementAssignmentsChanged=false;
    if(!p.rom().revision()) for(const auto &r:p.records(Table::Classes))
        if((r.original.size()>44 && u8(r.original,44)!=u8(r.bytes,44)) ||
           (r.romOffset<0 && p.movementTypes().entries().value(u8(r.bytes,44)).rules.airborne)) movementAssignmentsChanged=true;
    if(!p.rom().revision() && (p.movementTypes().requiresRuntime() || movementAssignmentsChanged)) movementInput=MovementInput{p.movementTypes(),p.rom(),expandedArmies,{}};
    const bool relocateClasses = hasUserExt || !cursorBoundaryKeys.isEmpty() || movementInput.has_value() || wideIdleHeight || !campaignStart.settings.isEmpty() || retailEventGates || !missionTables.isEmpty() || !battlefieldModels.isEmpty() || needsMissionRuntime || itemTrees || customStoryFlags || relocateAffinity || relocateItems || priorClassPlacement.has_value() ||
                                 p.classNamesModified() || p.personalNamesModified() ||
                                 (p.nameTables() && p.nameTables()->expandedRandom()) || expandedClasses || customSquads ||
                                 avatarEdits || armyRoutes || expandedArmies || relocateAttacks;
    if (relocateAttacks && !p.rom().revision() && p.attacks() &&
        p.attacks()->entries().size() > ActionTextPlacement::retailCount)
        p.loadTexts();
    // Retained sections must become actual native owners before they can enter an export.
    const auto pending = p.pendingLegacySections();
    if (!pending.isEmpty())
        throw Error("Imported sections still need native export support: " + pending.join(", "));
    std::optional<ConsumableTreeInput> itemTreeInput;
    std::optional<AnimationRoutes> exportAnimationRoutes;
    auto runtimeClasses = p.classData();

    exportPlan.derived({{0x10, 0x18}}); // CIC checksum is recalculated after all writers.
    exportPlan.add("records", {}, [&](QByteArray &image) {
        reporter.stage(1, "Building classes, items and encounters");
        for (auto table : {Table::Classes, Table::Items, Table::Consumables}) {
            if ((table == Table::Classes && relocateClasses) ||
                (table == Table::Items && relocateItems))
                continue;
            const auto &records = p.records(table);
            bool changed = false;
            for (const auto &r : records)
                if (r.bytes != r.original)
                    changed = true;
            if (!changed)
                continue;
            QByteArray data;
            for (const auto &r : records)
                data += r.bytes;
            auto compiled = compiler.compileData(data, directory, tableKey(table) + "_records");
            auto offset = records.front().romOffset;
            if (offset < 0 || offset + compiled.size() > image.size())
                throw Error("Built records exceed their ROM allocation");
            image.replace(offset, compiled.size(), compiled);
            result.report << QString("Compiled %1 records from generated C (%2 bytes)")
                                 .arg(tableKey(table))
                                 .arg(compiled.size());
        }
    }, exportOwners("records"));
    exportPlan.add("descriptions", {"records"}, [&](QByteArray &image) {
        for (const auto &bank : p.textBanks()) {
            if (!bank.modified())
                continue;
            auto compiled =
                compiler.compileData(bank.serialized(), directory, "descriptions_" + bank.spec.id);
            if (bank.spec.id == "classes" && p.rom().revision() == 0 &&
                (ClassTextPlacement::read(p.rom()) || bank.entries.size() != 225 ||
                 encodeLzss(compiled).size() > bank.resource.capacity)) {
                image =
                    linkClassText(Rom::fromBytes(image), compiled, int(bank.entries.size()));
            } else if (bank.spec.id == "items" && !p.rom().revision() &&
                       (ClassTextPlacement::read(p.rom(), true) || bank.entries.size() != 278 ||
                        encodeLzss(compiled).size() > bank.resource.capacity)) {
                image = linkClassText(Rom::fromBytes(image), compiled,
                                             int(bank.entries.size()), true);
            } else if (bank.spec.id == "actions" && !p.rom().revision() &&
                       (ActionTextPlacement::read(p.rom()) ||
                        bank.entries.size() != ActionTextPlacement::retailCount ||
                        encodeLzss(compiled).size() > bank.resource.capacity)) {
                image = linkActionText(Rom::fromBytes(image), compiled, int(bank.entries.size()));
            } else if (bank.spec.id == "locations" && !p.rom().revision() &&
                       (LocationTextPlacement::read(p.rom()) ||
                        encodeLzss(compiled).size() > bank.resource.capacity)) {
                image = linkLocationText(Rom::fromBytes(image), compiled);
            } else {
                QByteArray container;
                try {
                    container = bank.resource.container(compiled);
                } catch (const std::exception &e) {
                    throw Error(QString("Text bank \"%1\" (%2): %3")
                                    .arg(bank.spec.label, bank.spec.id,
                                         QString::fromUtf8(e.what())));
                }
                image.replace(bank.resource.romOffset, container.size(), container);
            }
            result.report << "Rebuilt " + bank.spec.label + " from edited C data";
        }
    }, exportOwners("descriptions"));
    exportPlan.add("encounters", {"records"}, [&](QByteArray &image) {
        if (p.encounters() && p.encounters()->modified()) {
            if (p.encounters()->rewards().modified()) {
                image = rebuildCreatureRewards(Rom::fromBytes(image),
                                                      p.encounters()->rewards(), compiler, directory);
                result.report << "Compiled weighted creature rewards for every byte-sized class ID; "
                                 "selection stays inside its original function and stack frame";
            }
            Encounters::verifyReader(p.rom());
            auto write = [&](const QByteArray &bytes, int offset, const QString &name) {
                const auto built = compiler.compileData(bytes, directory, name);
                if (built != bytes)
                    throw Error("Compiled encounter table differs from project");
                image.replace(offset, bytes.size(), built);
            };
            write(p.encounters()->retailPoolBytes(), Encounters::poolOffset, "encounter_pools");
            write(p.encounters()->rateBytes(), Encounters::rateOffset, "encounter_terrain_rates");
            write(p.encounters()->slotBytes(), Encounters::slotOffset, "encounter_terrain_slots");
            if (p.encounters()->scenarioRates().modified() ||
                (p.encounters()->globalRate().modified() && ScenarioRates::placement(p.rom()))) {
                image =
                    rebuildScenarioRates(Rom::fromBytes(image), p.encounters()->scenarioRates(),
                                         p.encounters()->globalRate(), compiler, directory);
                result.report << "Rebuilt independent scenario rates and inherited global values "
                                 "inside the original dispatcher";
            } else if (p.encounters()->globalRate().modified()) {
                const auto &rate = p.encounters()->globalRate();
                const auto code = compileEncounterOwner(compiler, "dispatcher", rate.assemblyDefinitions(),
                                                         directory, "encounter_dispatcher");
                if (code.size() != EncounterRate::codeSize)
                    throw Error("Encounter dispatcher exceeds its original allocation");
                image.replace(EncounterRate::romOffset, EncounterRate::codeSize, code);
                if (EncounterRate::load(Rom::fromBytes(image)).json() != rate.json())
                    throw Error("Compiled encounter rate differs from project");
                result.report << "Rebuilt the encounter dispatcher with independent 32-bit pass counts "
                                 "in its original instruction space";
            }
            result.report << "Compiled the original 45 scenario groups and 32 terrain rates/assignments into their "
                             "original allocations";
        }
    }, exportOwners("encounters"));
    exportPlan.add("custom-rewards", {"encounters"}, [&](QByteArray &image) {
        if (customSquads && !CreatureRewards::placement(Rom::fromBytes(image))) {
            image = rebuildCreatureRewards(Rom::fromBytes(image),
                                                  p.encounters()->rewards(), compiler, directory);
            result.report << "Rebuilt class reward rows alongside custom encounter rewards";
        }
    }, exportOwners("custom-rewards"));
    exportPlan.add("experience", {}, [&](QByteArray &image) {
        const bool expChanged = p.tools() && p.tools()->experienceModified();
        const bool trainChanged = p.tools() && p.tools()->gameRules().value("trainingBonus") !=
                                                   p.tools()->gameRules().loaded("trainingBonus");
        if (expChanged || trainChanged) {
            const auto loadedTools = ToolSettings::load(p.rom());
            if (expChanged && !loadedTools.available())
                throw Error("Experience source code changed outside its supported model");
            if (trainChanged && !loadedTools.gameRules().unavailable("trainingXp").isEmpty())
                throw Error(loadedTools.gameRules().unavailable("trainingXp"));
            const int percent = p.tools()->experiencePercent();
            const int bonus = p.tools()->gameRules().value("trainingBonus");
            constexpr int at = ToolSettings::experienceOwnerOffset;
            constexpr int size = ToolSettings::experienceOwnerSize;
            if (image.mid(at, size) != p.rom().bytes().mid(at, size))
                throw Error("Another rebuild owner overlaps the experience setting");
            QByteArray ownerBytes;
            if (percent == 100 && bonus == 0) {
                ownerBytes = acceptedRomBytes(at, size);
            } else {
                const auto baseOwner = compiler.acceptedOwner(at);
                QMap<QString, QByteArray> headers;
                for (const auto &hv : baseOwner["headers"].toArray()) {
                    const auto h = hv.toObject();
                    const auto bytes = readFile(":/game/" + h["source"].toString());
                    if (sha256(bytes) != h["sha256"].toString().toLatin1())
                        throw Error("Accepted experience header changed: " + h["name"].toString());
                    headers.insert(h["name"].toString(), bytes);
                }
                QMap<QString, quint32> symbols;
                const auto baseSyms = baseOwner["symbols"].toObject();
                for (auto it = baseSyms.begin(); it != baseSyms.end(); ++it)
                    symbols.insert(it.key(), quint32(it.value().toDouble()));
                // The maintained XP adaptation still uses the original helper names.
                for (const auto &[legacy, current] : QMap<QString, QString>{
                         {"func_0020BF7C", "battle_get_clash_flag_08"},
                         {"func_0020BF8C", "battle_get_session_flags"},
                         {"func_0020F9AC", "battle_side_zero_squad_has_item"}}.asKeyValueRange())
                    if (symbols.contains(current)) symbols.insert(legacy, symbols.value(current));
                symbols.insert("lc_xp_small_weight", 0x801e66d0u);
                symbols.insert("lc_xp_large_weight", 0x801e66d8u);
                symbols.insert("lc_xp_settings",
                               ToolSettings::experienceOwnerAddress + ToolSettings::experienceFooterOffset);
                const auto compiled = compiler.compileModule(
                    readFile(":/game/tools/experience.c"), directory, "experience_owner",
                    ToolSettings::experienceOwnerAddress, headers, symbols);
                if (compiled.entries.value("func_002190AC") != ToolSettings::experienceOwnerAddress)
                    throw Error("Compiled experience entry differs from its retail address");
                ownerBytes = ToolSettings::wrapCompiledExperience(compiled.bytes, percent, bonus);
                if (sha256(ownerBytes.first(ToolSettings::experienceFooterOffset)) !=
                    ToolSettings::compiledExperienceSha256())
                    throw Error("Compiled experience C differs from its pinned digest");
            }
            image.replace(at, size, ownerBytes);
            const auto reopened = ToolSettings::load(Rom::fromBytes(image));
            if (!reopened.available() || reopened.experiencePercent() != percent ||
                !reopened.gameRules().unavailable("trainingXp").isEmpty() ||
                reopened.gameRules().value("trainingBonus") != bonus)
                throw Error("Rebuilt experience setting failed readback");
            result.report << QString("Compiled battle XP C owner (scale %1%, training bonus +%2) in "
                                     "its original combat allocation")
                                 .arg(percent)
                                 .arg(bonus);
        }
    }, exportOwners("experience"));
    exportPlan.add("consumable-effects", {"records"}, [&](QByteArray &image) {
        if (p.consumableEffects() && p.consumableEffects()->needsCBuild()) {
            const auto &effects = *p.consumableEffects();
            ConsumableEffects::load(p.rom()); // Authenticate the complete owner and dispatch table.
            const auto compiled = compiler.compileQualifiedOwner(ConsumableEffects::runtimeOwner(), directory, "consumable_effects");
            const auto built = effects.runtimeImage(compiled.code);
            image.replace(ConsumableEffects::romOffset, ConsumableEffects::codeSize, built);
            result.report << "Compiled consumable effects from accepted-derived C with all ten authored models; retained the original resident allocation";
        }
    }, exportOwners("consumable-effects"));
    exportPlan.add("shops", {"descriptions"}, [&](QByteArray &image) {
        if (p.shops() &&
            (p.shops()->modified() || priorShopPlacement)) {
            // Recompile owned shop code even when stock is unchanged. Reopening an
            // older export must receive current runtime fixes without a dummy edit.
            image = rebuildShops(Rom::fromBytes(image), *p.shops(), compiler, directory);
            result.report << "Compiled shop stock, producer and halfword readers; retained original "
                             "RAM allocations";
        }
    }, exportOwners("shops"));
    exportPlan.add("promotion", {"consumable-effects", "shops"}, [&](QByteArray &image) {
        if(itemTrees)itemTreeInput=ConsumableTreeInput{*p.consumableEffects(),Rom::fromBytes(image)};
        if (!expandedClasses)
            rebuildPromotion(p, compiler, directory, image, result.report);
    }, exportOwners("promotion"));
    exportPlan.add("automatic-promotion", {"promotion"}, [&](QByteArray &image) {
        if (p.promotion() && p.promotion()->automatic.modified()) {
            image = p.promotion()->automatic.rebuild(image);
            result.report << "Updated class requirements in the game's evolution, attack-transformation and mission-end consumers";
        }
    }, exportOwners("automatic-promotion"));
    exportPlan.add("portraits", {"descriptions"}, [&](QByteArray &image) {
        if (relocateClasses && avatarEdits) {
            auto &classData = runtimeClasses;
            if (avatarEdits) {
                auto bundles = p.avatarArtwork()->decodedBundles();
                for (auto it = bundles.begin(); it != bundles.end(); ++it)
                    it.value() = compiler.compileData(it.value(), directory,
                                                      QString("portrait_%1").arg(it.key()));
                image =
                    p.avatarArtwork()->rebuild(Rom::fromBytes(image), classData, bundles);
                result.report << QString(
                                     "Compiled %1 independent portraits and rebuilt their directory "
                                     "and class selectors")
                                     .arg(bundles.size());
            }
        }
    }, exportOwners("portraits"));
    std::optional<CustomRuntimeBuild> custom;
    quint32 bodyHeight = 0;
    exportPlan.add("class-runtime", {"portraits", "promotion", "automatic-promotion", "custom-rewards"}, [&](QByteArray &image) {
        if (relocateClasses) {
            auto &classData = runtimeClasses;
            auto offset = priorClassPlacement ? priorClassPlacement->dataRomOffset
                                              : quint32((image.size() + 15) & ~qsizetype(15));
            const auto &data = classData;
            const auto classImage = data.build(0x80243db0);
            auto dataSize = classImage.bytes.size() +
                                  (itemData ? itemData->build(classImage.layout.end).size() : 0);
            if (relocateAttacks)
                dataSize += p.attacks()->build(classImage.layout.indexBase + quint32(dataSize)).size() +
                            AttackPlacement::codeCapacity;
            if(expandedArmies) {
                const auto capacityBase=(classImage.layout.indexBase+quint32(dataSize)+65535U)&~65535U;
                capacityRuntime=prepareCapacityRuntime(capacityBase,p.rom());
            }
            if (priorClassPlacement &&
                dataSize > priorClassPlacement->layout.end - priorClassPlacement->layout.indexBase &&
                quint64(priorClassPlacement->dataRomOffset) + priorClassPlacement->layout.end -
                        priorClassPlacement->layout.indexBase !=
                    quint64(image.size()))
                offset = quint32((image.size() + 15) & ~qsizetype(15));
            quint32 customIndex=0;
            std::function<QByteArray(quint32, quint32)> residentBuilder;
            if (customSquads) {
                const auto classEnd = quint64(offset) + (expandedArmies?0x40000:dataSize);
                const auto prospectiveEnd = qMax(quint64(image.size()), classEnd);
                auto index = quint32((prospectiveEnd + 15) & ~quint64(15));
                const int poolSlots = p.encounters()->slotsPerPool();
                const auto bytes = p.encounters()->customSquads().bytes(0x2800000, poolSlots).size() +
                                   (poolSlots > 10 ? (45 * poolSlots * 2 + 3) & ~3 : 0);
                if (priorCustom) {
                    const auto before = priorCustom->dataOffset;
                    const bool separate = quint64(before) + bytes <= offset || before >= classEnd;
                    const bool append = before >= prospectiveEnd;
                    const bool reuse = bytes <= priorCustom->dataSize &&
                                       quint64(before) + bytes <= quint64(image.size()) &&
                                       image.mid(before, bytes) == QByteArray(bytes, char(-1));
                    if (separate && (append || reuse))
                        index = before;
                }
                customIndex=index;
                residentBuilder = [&](quint32 address, quint32 capacity) {
                    custom = buildCustomRuntime(compiler, directory, address, capacity, customIndex,
                                                p.encounters()->slotsPerPool(),
                                                int(p.encounters()->customSquads().profiles().size()),
                                                capacityRuntime?capacityRuntime->symbols:QMap<QString,quint32>{});
                    if(capacityRuntime) {
                        capacityRuntime->custom=custom->code.entries;
                        capacityRuntime->custom["lc_custom_state"]=custom->stateAddress;
                    }
                    return custom->bytes;
                };
            }
            if (retailEventGates) {
                const auto priorBuilder = residentBuilder;
                residentBuilder = [&, priorBuilder](quint32 address, quint32 capacity) {
                    const auto gate = buildRetailEventGateRuntime(compiler, directory, address);
                    auto bytes = gate.bytes;
                    eventGateBridge = gate.entries.value("lc_event_gate_bridge");
                    if (!eventGateBridge || bytes.isEmpty() || bytes.size() % 16 || quint32(bytes.size()) > capacity)
                        throw Error("The editable event condition helper exceeds resident storage");
                    if (priorBuilder) bytes += priorBuilder(address + quint32(bytes.size()), capacity - quint32(bytes.size()));
                    return bytes;
                };
            }
            if (needsMissionRuntime) {
                const auto priorBuilder = residentBuilder;
                residentBuilder = [&, priorBuilder](quint32 address, quint32 capacity) {
                    missionRuntime = buildMissionRuntime(p, compiler, directory, address, capacity);
                    auto bytes = missionRuntime->bytes;
                    if (bytes.isEmpty() || bytes.size() % 16 || quint32(bytes.size()) > capacity)
                        throw Error("The authored mission runtime exceeds resident storage");
                    if (priorBuilder) bytes += priorBuilder(address + quint32(bytes.size()), capacity - quint32(bytes.size()));
                    return bytes;
                };
            }
            if (!battlefieldModels.isEmpty()) {
                const auto priorBuilder = residentBuilder;
                residentBuilder = [&, priorBuilder](quint32 address, quint32 capacity) {
                    const quint32 tableSize = (quint32(battlefieldModels.size()) + 15U) & ~15U;
                    const quint32 lead = address < 0x80188000 ? 0x80188000 - address : 0;
                    if (capacity < lead + tableSize)
                        throw Error("The independent battlefield model table exceeds resident storage");
                    auto bytes = priorBuilder ? priorBuilder(address, capacity - tableSize) : QByteArray{};
                    const auto tableAt = qMax(lead, (quint32(bytes.size()) + 15U) & ~15U);
                    if (tableAt + tableSize > capacity)
                        throw Error("The independent battlefield model table overlaps resident code");
                    bytes += QByteArray(tableAt - bytes.size(), 0);
                    battlefieldModelAddress = address + tableAt;
                    bytes += battlefieldModels;
                    bytes += QByteArray(tableSize - battlefieldModels.size(), 0);
                    return bytes;
                };
            }
            auto classes = buildClassRuntime(
                data, compiler, directory, offset,
                customStoryFlags || expandedClasses || (priorClassPlacement && priorClassPlacement->saves.installed()),
                residentBuilder, itemData ? &*itemData : nullptr,capacityRuntime?&*capacityRuntime:nullptr,
                relocateAttacks ? &*p.attacks() : nullptr, relocateAffinity ? &affinity : nullptr, customStoryFlags, itemTreeInput ? &*itemTreeInput : nullptr, missionTables, &campaignStart, wideIdleHeight, movementInput ? &*movementInput : nullptr, cursorBoundaryKeys, sceneLogic, hasUserExt);
            // Codec/adapters can grow independently of the class records. Once the
            // complete linked size is known, move a growing non-tail allocation as
            // a whole and relink its ROM loader and optional encounter library.
            if(priorClassPlacement && offset==priorClassPlacement->dataRomOffset &&
               classes.data.bytes.size()>priorClassPlacement->layout.end-priorClassPlacement->layout.indexBase &&
               quint64(offset)+priorClassPlacement->layout.end-priorClassPlacement->layout.indexBase!=quint64(image.size())) {
                offset=quint32((image.size()+15)&~qsizetype(15));
                customIndex=quint32((quint64(offset)+std::max<qsizetype>(classes.data.bytes.size(),expandedArmies?0x40000:0)+15)&~quint64(15));
                if(capacityRuntime)capacityRuntime=prepareCapacityRuntime(capacityRuntime->base,p.rom());
                classes=buildClassRuntime(data,compiler,directory,offset,
                    customStoryFlags || expandedClasses || priorClassPlacement->saves.installed(),residentBuilder,
                    itemData?&*itemData:nullptr,capacityRuntime?&*capacityRuntime:nullptr,
                    relocateAttacks ? &*p.attacks() : nullptr, relocateAffinity ? &affinity : nullptr, customStoryFlags, itemTreeInput ? &*itemTreeInput : nullptr, missionTables, &campaignStart, wideIdleHeight, movementInput ? &*movementInput : nullptr, cursorBoundaryKeys, sceneLogic, hasUserExt);
            }
            // The save codec/adapters also grow a newly appended class allocation.
            // Reserve the squad library after the complete linked data, not just
            // the initial record/name estimate used before compilation.
            if (custom && custom->indexRomOffset >= offset &&
                custom->indexRomOffset < quint64(offset) + classes.data.bytes.size()) {
                customIndex = quint32((qMax(quint64(image.size()),
                    quint64(offset) + std::max<qsizetype>(classes.data.bytes.size(), expandedArmies ? 0x40000 : 0)) + 15) & ~quint64(15));
                if (capacityRuntime) capacityRuntime = prepareCapacityRuntime(capacityRuntime->base, p.rom());
                classes = buildClassRuntime(data, compiler, directory, offset,
                    customStoryFlags || expandedClasses || (priorClassPlacement && priorClassPlacement->saves.installed()),
                    residentBuilder, itemData ? &*itemData : nullptr, capacityRuntime ? &*capacityRuntime : nullptr,
                    relocateAttacks ? &*p.attacks() : nullptr, relocateAffinity ? &affinity : nullptr, customStoryFlags, itemTreeInput ? &*itemTreeInput : nullptr, missionTables, &campaignStart, wideIdleHeight, movementInput ? &*movementInput : nullptr, cursorBoundaryKeys, sceneLogic, hasUserExt);
            }
            if(custom && custom->indexRomOffset >= offset && quint64(offset)+classes.data.bytes.size()>custom->indexRomOffset)
                throw Error("Expanded army data overlaps the custom encounter library");
            movementPlacement=classes.movement;
            cursorBoundary=classes.cursorBoundary;
            missionTableAddress = classes.missionTableAddress;
            campaignBridge=classes.campaignBridge;
            sceneLogicEntry=classes.sceneLogic;
            classes.removeResident = (priorCustom.has_value() && !customSquads) ||
                                     (priorEventGates && !retailEventGates);
            const auto menus = expandedClasses
                                   ? std::optional<PromotionRuntimeBuild>(buildPromotionRuntime(
                                         p.rom(), classes.data.layout, *p.promotion(), compiler,
                                         directory, familyTabs))
                                   : std::nullopt;
            image =
                linkClassRuntime(Rom::fromBytes(image), classes, menus ? &*menus : nullptr);
            bodyHeight = classes.bodyHeight;
            if (menus)
                result.report
                    << QString(
                           "Compiled expanded promotion, selection and category menus for %1 classes; "
                           "rebuilt description routing and SRAM/Controller Pak conversion")
                           .arg(classes.data.layout.count);
            result.report << QString("Rebuilt %1 classes with relocated names, appearance data and "
                                     "source-built initialization (%2 bytes of RAM)")
                                 .arg(classes.data.layout.count)
                                 .arg(classes.data.bytes.size());
        }
    }, exportOwners("class-runtime") + (expandedClasses ? exportOwners("promotion-menus") : ExportPlan::Ranges{}));
    exportPlan.add("body-height", {"class-runtime"}, [&](QByteArray &image) {
        if (bodyHeight) {
            installPoseHeightRuntime(image, p.rom(), bodyHeight, compiler, directory);
            result.report << "Compiled body-height lookup for wide idle frames";
        }
    }, exportOwners("body-height"));
    exportPlan.add("custom-encounters", {"class-runtime"}, [&](QByteArray &image) {
        if (custom) {
            image = installCustomEncounters(Rom::fromBytes(image), p.encounters()->customSquads(),
                *custom, compiler, directory, priorCustom, p.encounters()->poolBytes(), p.encounters()->slotsPerPool());
            result.report << QString("Compiled %1 custom squads and their battle behavior; %2 bytes reserved in reclaimed resident storage within 4 MB RAM")
                .arg(p.encounters()->customSquads().profiles().size()).arg(custom->bytes.size());
        } else if (priorCustom) {
            result.report << "Removed custom squad callers and returned their resident allocation to the heap";
        }
    }, exportOwners("custom-encounters"));
    exportPlan.add("class-family", {"class-runtime"}, [&](QByteArray &image) {
        if (relocateItems)
            result.report << QString("Rebuilt %1 equipment records, names and their runtime references "
                                     "within 4 MB RAM")
                                 .arg(itemData->entries().size());
        if (p.rom().revision() == 0 &&
            !(p.promotion() && (p.promotion()->expanded || p.promotion()->modified())) &&
            p.manifest().value("records").toObject().value("classes").toObject().size() > 0) {
            // The standalone army_org_get_class_change_family adaptation retains its own artifact name.
            const QString getter = ":/game/accepted/func_000bbd50.c";
            auto function = compiler.compile(readFile(getter), directory, QFileInfo(getter).baseName(), 0x801cf2f0, ".text");
            if (function.size() != 0x30 || function != p.rom().bytes().mid(0xbbd50, 0x30))
                throw Error("Source-built class-family getter differs from the loaded ROM; this "
                            "runtime needs its own source owner");
            image.replace(0xbbd50, 0x30, function);
            result.report << "Compiled accepted class-family C at Army RAM 0x801CF2F0; verified its "
                             "complete 48-byte owner";
        }
    }, exportOwners("class-family"));
    exportPlan.add("scenarios", {"custom-encounters", "body-height"}, [&](QByteArray &image) {
        reporter.stage(2, "Building scenarios and story");
        if (!p.scenarioBattlefields().isEmpty() || (p.scenarios() && p.scenarios()->modified()) || (p.training() && p.training()->modified())) {
            p.loadScenarios();
            auto plan = p.scenarios()->plan(p.classData());
            QByteArray trainingTable;
            if(p.training() && p.training()->modified()) {
                p.training()->validate(p.classData(),int(p.records(Table::Items).size()));
                trainingTable=p.training()->plan(plan.enemies);
            }
            const auto resources = ScenarioResources::load(Rom::fromBytes(image));
            // The user-authored library and each scenario compile during this export.
            if (plan.enemies != resources.enemyData())
                plan.enemies = compiler.compileData(plan.enemies, directory, "scenario_squads");
            for (auto it = plan.esets.begin(); it != plan.esets.end(); ++it)
                it.value() =
                    compiler.compileData(it.value(), directory, QString("scenario_%1").arg(it.key()));
            image = resources.rebuild(Rom::fromBytes(image), plan.enemies, plan.esets);
            bool independent = false;
            for (const auto &row : p.scenarios()->entries())
                for (const auto &squad : row.squads) independent |= independentSquad(squad);
            if (independent) {
                image = rebuildScenarioMembers(Rom::fromBytes(image), compiler, directory);
                result.report << "Compiled independent scenario members into the original constructor allocation";
            }
            if(!trainingTable.isEmpty()) {
                if(image.mid(Training::tableOffset,Training::tableSize)!=p.rom().bytes().mid(Training::tableOffset,Training::tableSize))
                    throw Error("Another owner overlaps the training table");
                image.replace(Training::tableOffset,Training::tableSize,compiler.compileData(trainingTable,directory,"training_opponents"));
                bool independentTraining=false;
                for(const auto &row:p.training()->entries()) independentTraining|=independentSquad(row.squad);
                if(independentTraining) {
                    const QMap<QString,quint32> symbols{{"load_resource",0x8009dbb8},{"resource_size",0x8009daf4},
                        {"free_resource",0x800712c4},{"load_archive",0x8007acb0},{"copy_bytes",0x80080998},
                        {"clear_bytes",0x80093380},{"construct_member",0x801d0840},{"prepare_battle",0x80172394},
                        {"set_mode",0x8017223c},{"release_battle",0x801707f4}};
                    const auto code=compiler.compileModule(readFile(":/game/tools/training-constructor.c"),directory,
                        "training_constructor",0x801d0a8c,{},symbols).fitOwner(0xa5c);
                    const auto original=image.mid(0x23a5ec,0xa5c);
                    if(original!=code && sha256(original)!=QByteArray("0c893885b08c8c8a42810d57327bd7c86fbaca2dbdd286c1599868903563721c"))
                        throw Error("Training constructor has an unknown modification");
                    image.replace(0x23a5ec,0xa5c,code);
                }
                if(Training::load(Rom::fromBytes(image)).json()!=p.training()->json())
                    throw Error("Training export failed readback");
                result.report<<"Compiled training opponents and price factors; retained special story entries.";
            }
            result.report << QString("Rebuilt %1 scenarios and %2 squad templates through original "
                                     "resource links; shared scenarios retain independent edits")
                                 .arg(plan.esets.size())
                                 .arg(plan.enemies.size() / 35);
        }
    }, exportOwners("scenarios"));
    exportPlan.add("towns", {"scenarios", "shops"}, [&](QByteArray &image) {
        if ((p.world() && p.world()->modified()) || (p.mapEdits() && p.mapEdits()->modified())) {
            for (const auto &entry : p.scenarioBattlefields()) {
                const int key = entry.toObject()["key"].toInt();
                const int worldSites = p.world() ? p.world()->siteCount(key)
                                                 : ScenarioWorld::load(Rom::fromBytes(image)).siteCount(key);
                const int mapSites = p.mapEdits() ? int(p.mapEdits()->points(key).size())
                                                  : int(ScenarioMap::load(Rom::fromBytes(image), key).points.size());
                if (worldSites != mapSites)
                    throw Error(QString("Scenario %1 site count (%2) differs from map site positions (%3); "
                                        "use world.scenario.set addSite/removeSiteRow to keep them aligned")
                                    .arg(key).arg(worldSites).arg(mapSites));
            }
        }
        if (p.world() && p.world()->modified()) {
            p.loadShops();
            for (int id = 1; id <= ScenarioWorld::townCount; ++id)
                if (u8(p.world()->town(id), 27) >= p.shops()->size())
                    throw Error(QString("Stronghold %1 references a missing shop").arg(id));
            auto plan = p.world()->plan();
            const auto worldRom = Rom::fromBytes(image);
            const auto resources = WorldResources::load(worldRom);
            if (plan.towns != resources.towns(worldRom))
                plan.towns = compiler.compileData(plan.towns, directory, "scenario_towns");
            for (auto it = plan.treasures.begin(); it != plan.treasures.end(); ++it)
                it.value() =
                    compiler.compileData(it.value(), directory, QString("treasure_%1").arg(it.key()));
            for (auto it = plan.sites.begin(); it != plan.sites.end(); ++it)
                it.value() =
                    compiler.compileData(it.value(), directory, QString("sites_%1").arg(it.key()));
            image = resources.rebuild(worldRom, plan.towns, plan.treasures, plan.sites);
            result.report << QString("Rebuilt global sites, %1 treasure lists and %2 allegiance lists "
                                     "through original resource links")
                                 .arg(plan.treasures.size())
                                 .arg(plan.sites.size());
        }
    }, exportOwners("towns"));
    exportPlan.add("maps", {"towns"}, [&](QByteArray &image) {
        if(p.mapEdits() && p.mapEdits()->modified()){
            image=p.mapEdits()->rebuild(Rom::fromBytes(image));
            result.report << QString("Rebuilt %1 shared battlefield maps: geometry, terrain grids and site placements").arg(p.mapEdits()->changedMaps());
        }
    }, exportOwners("maps"));
    exportPlan.add("events", {"class-runtime", "maps"}, [&](QByteArray &image) {
        if ((p.scenePrograms() && p.scenePrograms()->modified()) ||
            (p.sceneEvents() && p.sceneEvents()->modified())) {
            p.scenePrograms()->validateReferences(Rom::fromBytes(image),
                                                  p.dialogues() ? &*p.dialogues() : nullptr);
            auto plan = p.scenePrograms()->plan();
            for (auto it = plan.begin(); it != plan.end(); ++it)
                it.value() =
                    compiler.compileData(it.value(), directory, QString("scene_%1").arg(it.key()));
            auto authored = p.scenePrograms()->authoredPlan();
            for (auto &scene : authored)
                scene.program = compiler.compileData(scene.program, directory, "scene_" + scene.id);
            const auto events = p.sceneEvents() ? *p.sceneEvents() : SceneEvents::load(p.rom());
            events.validate(*p.scenePrograms());
            auto eventPlan = events.plan();
            for (auto it = eventPlan.rows.begin(); it != eventPlan.rows.end(); ++it)
                it.value() =
                    compiler.compileData(it.value(), directory, QString("event_%1").arg(it.key()));
            image = SceneProgramResources::rebuild(Rom::fromBytes(image), plan, authored,
                                                          &eventPlan);
            result.report
                << QString("Compiled and rebuilt %1 event script rows").arg(eventPlan.rows.size());
            result.report
                << QString("Compiled and rebuilt %1 scene programs through original resource links")
                       .arg(plan.size());
        }
    }, exportOwners("events"));
    exportPlan.add("dialogue", {"events"}, [&](QByteArray &image) {
        if (p.dialogues() && p.dialogues()->modified()) {
            auto plan = p.dialogues()->plan();
            for (auto it = plan.begin(); it != plan.end(); ++it)
                it.value() =
                    compiler.compileData(it.value(), directory, QString("dialogue_%1").arg(it.key()));
            image = DialogueResources::rebuild(Rom::fromBytes(image), plan);
            result.report
                << QString("Compiled and rebuilt %1 dialogue archives through original resource links")
                       .arg(plan.size());
        }
    }, exportOwners("dialogue"));
    exportPlan.add("category-icons", {"promotion", "class-runtime"}, [&](QByteArray &image) {
        reporter.stage(3, "Building artwork and animations");
        if (p.categoryIcons() && (p.categoryIcons()->modified() || familyTabs)) {
            auto pack = p.categoryIcons()->decodedPack(p.promotion() ? &*p.promotion() : nullptr);
            pack = compiler.compileData(pack, directory, "class_category_icons");
            image = p.categoryIcons()->rebuild(Rom::fromBytes(image), pack);
            result.report << "Compiled class category icons and family tab assignments";
        }
    }, exportOwners("category-icons"));
    exportPlan.add("item-icons", {"class-runtime", "scenarios"}, [&](QByteArray &image) {
        if(p.iconArtwork() && p.iconArtwork()->modified()) {
            auto packs=p.iconArtwork()->decodedPacks();
            for(int i=0;i<2;++i)packs[i]=compiler.compileData(packs[i],directory,QString("icon_pack_%1").arg(i));
            image=p.iconArtwork()->rebuild(Rom::fromBytes(image),packs);
            result.report << "Compiled and rebuilt both shared item-icon packs through their original resource loaders";
        }
    }, exportOwners("item-icons"));
    exportPlan.add("army-artwork", {"class-runtime", "scenarios"}, [&](QByteArray &image) {
        if(p.armyArtwork() && p.armyArtwork()->pixelsModified()) {
            auto packs=p.armyArtwork()->decodedPacks();
            for(int i=0;i<6;++i)packs[i]=compiler.compileData(packs[i],directory,QString("army_atlas_%1").arg(i));
            image=p.armyArtwork()->rebuild(Rom::fromBytes(image),packs);
            result.report << "Compiled all six Army/formation atlases and retained shared front/back resource operands";
        }
    }, exportOwners("army-artwork"));
    exportPlan.add("animation-overrides", {"custom-encounters", "body-height"}, [&](QByteArray &image) {
        if (p.animationOverrides() && p.animationOverrides()->available() &&
            (p.animationOverrides()->modified() || !p.animationOverrides()->entries().isEmpty())) {
            const auto classes = p.classData();
            auto overrides = *p.animationOverrides();
            if (!overrides.entries().isEmpty()) {
                p.loadAnimationRoutes();
                overrides.setEntries(overrides.entries(), p.rom(), classes, *p.animationRoutes());
            }
            if (overrides.needsRebuild(classes)) {
                image = rebuildAnimationOverrides(Rom::fromBytes(image), overrides,
                                                         classes, compiler, directory);
                result.report << (overrides.entries().isEmpty()
                                      ? "Removed animation overrides and restored source-built "
                                        "original instructions"
                                      : QString(
                                            "Compiled %1 Normal/Blocked animation overrides from "
                                            "maintained sources; the existing patch requires 8 MB RAM")
                                            .arg(overrides.entries().size()));
            }
        }
    }, exportOwners("animation-overrides"));
    exportPlan.add("body-markers", {"animation-overrides"}, [&](QByteArray &image) {
        if(p.animationSequences()&&(p.animationSequences()->modified()||!p.animationSequences()->groups().isEmpty())) {
            const auto &sequences=*p.animationSequences();
            const auto beforeMarkers=image;
            image=rebuildBodyMarkers(Rom::fromBytes(image),p.rom(),sequences.requiresMarkerRuntime(),compiler,directory);
            if(image!=beforeMarkers)result.report<<(sequences.requiresMarkerRuntime()?"Compiled wide-frame equipment marker scans within the original code allocation":"Restored source-built original equipment marker scans");
        }
    }, exportOwners("body-markers"));
    exportPlan.add("animation-sequences", {"body-markers"}, [&](QByteArray &image) {
        exportAnimationRoutes=p.animationRoutes();
        if(p.animationSequences()&&(p.animationSequences()->modified()||!p.animationSequences()->groups().isEmpty())) {
            p.loadAnimationRoutes();
            const auto &sequences=*p.animationSequences();
            p.validateAnimationAssignments();
            sequences.validate(*p.animationRoutes(),p.records(Table::Classes).size());
            const auto plan=sequences.plan(Rom::fromBytes(image));
            const auto compiled=plan.payload.isEmpty()?QByteArray{}:compiler.compileData(plan.payload,directory,"private_animation_resources");
            image=sequences.materialize(Rom::fromBytes(image),plan,compiled);
            const auto root=compiler.compileData(plan.directory.decoded(),directory,"private_animation_directory");
            image=plan.directory.rebuild(Rom::fromBytes(image),root);
            exportAnimationRoutes=sequences.exportRoutes(*p.animationRoutes(),plan);
            const auto actual=AnimationSequences::load(Rom::fromBytes(image));
            if(actual.groups().size()!=sequences.groups().size())throw Error("Private sequence count differs after export");
            for(auto it=sequences.groups().cbegin();it!=sequences.groups().cend();++it){
                const auto *reopened=actual.find(it.key()/4,it.key()%4);
                if(!reopened||reopened->controls()!=it->descriptor.controls()||reopened->members().size()!=it->descriptor.members().size())
                    throw Error("Private animation controls differ after export");
                for(int art=0;art<reopened->members().size()-4;++art)
                    if(it->descriptor.members()[art+4]&&reopened->sprite(art)!=it->descriptor.sprite(art))throw Error("Private animation pixels differ after export");
            }
            result.report<<QString("Compiled %1 private class/body animation descriptors and isolated their controls and sprites").arg(sequences.groups().size());
        }
    }, exportOwners("animation-sequences"));
    exportPlan.add("animation-routes", {"animation-sequences", "scenarios"}, [&](QByteArray &image) {
        if (exportAnimationRoutes && p.animationSequences())
            exportAnimationRoutes->setPrivatePoses(p.privatePoseMappings());
        if (exportAnimationRoutes && exportAnimationRoutes->modified()) {
            const auto compiled = compiler.compileData(exportAnimationRoutes->decodedResource(),
                                                       directory, "class_animation_routes");
            const auto copyLoads = compiler.assembleOwner(
                readFile(":/game/art/animation-copy.s"), directory, "class_animation_copy", 0x80000000);
            image =
                exportAnimationRoutes->rebuild(Rom::fromBytes(image), compiled, copyLoads);
            result.report << QString("Compiled class-animation routes for %1 table rows and preserved "
                                     "the other compound-resource sections")
                                 .arg(exportAnimationRoutes->rowCount());
        }
    }, exportOwners("animation-routes"));
    exportPlan.add("body-selection", {"animation-routes"}, [&](QByteArray &image) {
        if (exportAnimationRoutes) {
            const auto beforeSelection = image;
            image = rebuildBodySelection(Rom::fromBytes(image), p.rom(),
                                                exportAnimationRoutes->privatePoses(), compiler, directory);
            if (image != beforeSelection)
                result.report << "Compiled linked-body and leader selection from C within their original code allocations";
        }
    }, exportOwners("body-selection"));
    exportPlan.add("pose-runtime", {"body-selection"}, [&](QByteArray &image) {
        if (exportAnimationRoutes) {
            const auto beforePose = image;
            image = rebuildPoseRuntime(Rom::fromBytes(image), p.rom(),
                exportAnimationRoutes->privatePoses(), p.animationSequences() && p.animationSequences()->requiresWideStates(),
                exportAnimationRoutes->hasBodyPolicies(), compiler, directory);
            if (image != beforePose)
                result.report << "Compiled private-pose execution and class record lookup within their original allocations";
        }
    }, exportOwners("pose-runtime"));
    exportPlan.add("body-visual-policy", {"pose-runtime"}, [&](QByteArray &image) {
        if (exportAnimationRoutes) {
            const auto beforeVisual = image;
            image = rebuildBodyVisualPolicy(Rom::fromBytes(image), p.rom(),
                *exportAnimationRoutes, compiler, directory);
            if (image != beforeVisual)
                result.report << "Compiled complete body/equipment C owners within their original allocations";
        }
    }, exportOwners("body-visual-policy"));
    exportPlan.add("combat-artwork", {"body-visual-policy"}, [&](QByteArray &image) {
        if (p.combatArtwork() && p.combatArtwork()->modified()) {
            auto resources = p.combatArtwork()->decodedResources();
            int ordinal = 0;
            for (auto it = resources.begin(); it != resources.end(); ++it)
                it.value() = compiler.compileData(it.value(), directory, QString("combat_art_%1").arg(ordinal++));
            image = p.combatArtwork()->rebuild(Rom::fromBytes(image), resources);
            result.report << QString("Compiled %1 combat artwork resources and preserved descriptor-local sharing").arg(resources.size());
        }
    }, exportOwners("combat-artwork"));
    exportPlan.add("chaos-counter", {"class-runtime"}, [&](QByteArray &image) {
        reporter.stage(4, "Building attacks and game rules");
        BuildResult staged{image, {}};
        rebuildChaosCounter(p, compiler, directory, staged);
        image = std::move(staged.image);
        result.report += staged.report;
    }, exportOwners("chaos-counter"));
    exportPlan.add("display-tools", {"chaos-counter"}, [&](QByteArray &image) {
        BuildResult staged{image, {}};
        rebuildDisplayTools(p, compiler, directory, staged);
        image = std::move(staged.image);
        result.report += staged.report;
    }, exportOwners("display-tools"));
    exportPlan.add("high-attack", {"events", "animation-overrides", "class-runtime"}, [&](QByteArray &image) {
        BuildResult staged{image, {}};
        rebuildHighAttack(p, compiler, directory, staged);
        image = std::move(staged.image);
        result.report += staged.report;
    }, exportOwners("high-attack"));
    exportPlan.add("persuasion", {"class-runtime"}, [&](QByteArray &image) {
        if (relocateAffinity)
            result.report << "Compiled combat-affinity groups and leader strengths into permanent storage";
        if (p.encounters() && p.encounters()->persuasion().modified()) {
            if (image.mid(Persuasion::ownerOffset,Persuasion::ownerSize) !=
                p.rom().bytes().mid(Persuasion::ownerOffset,Persuasion::ownerSize))
                throw Error("Another export owner overlaps persuasion affinity");
            image = rebuildPersuasion(Rom::fromBytes(image), p.encounters()->persuasion(), compiler, directory);
            result.report << "Compiled the persuasion starting-score table and preserved health, temperament and custom squad overrides";
        }
    }, exportOwners("persuasion"));
    exportPlan.add("game-rules", {"class-runtime"}, [&](QByteArray &image) {
        const auto ruleBuilds = p.tools() ? p.tools()->gameRules().builds() : QVector<RuleBuild>{};
        if (!ruleBuilds.isEmpty()) {
            for (const auto &owner : ruleBuilds) {
                if (owner.name == "goth") {
                    BuildResult staged{image, {}};
                    rebuildGothRuntime(p, compiler, directory, staged);
                    image = std::move(staged.image);
                    result.report += staged.report;
                    continue;
                }
                if (image.mid(owner.offset, owner.size) != p.rom().bytes().mid(owner.offset, owner.size))
                    throw Error("Another rebuild owner overlaps the " + owner.name + " rule");
                QByteArray bytes;
                if (owner.name == "clock") {
                    const auto &rules = p.tools()->gameRules();
                    const int day = rules.value("dayLength") * 60 / 100;
                    const int night = rules.value("nightLength") * 60 / 100;
                    if (day == 60 && night == 60) {
                        bytes = acceptedRomBytes(owner.offset, owner.size);
                    } else {
                        const auto sites = QJsonDocument::fromJson(readFile(":/game/tools/game-rules.json")).object();
                        const auto recipe = sites["clock"].toObject()["compiled"].toObject();
                        bytes = compiler.compileQualifiedOwner(recipe, directory, "rule_clock").code;
                        bytes.append(char(0xc2)).append(char(0)).append(char(night)).append(char(day));
                    }
                } else if (owner.acceptedOwner) {
                    const auto &rules = p.tools()->gameRules();
                    const int compileStart = owner.ownerStart ? owner.ownerStart : owner.offset;
                    bytes = compiler.compileAcceptedOwner(compileStart, directory, "rule_" + owner.name);
                    if (owner.ownerStart)
                        bytes = bytes.mid(owner.offset - owner.ownerStart, owner.size);
                    if (owner.name == "statusAttributes")
                        bytes = withStatusAttributes(bytes, rules.value("poisonStrength") != 10 ||
                            rules.value("powerUpStrength") != 10 || rules.value("powerDownStrength") != 10);
                    else if (owner.name == "statusPowerUp" || owner.name == "statusPowerDown")
                        bytes = withStatusStrength(bytes, owner.name,
                            rules.value(owner.name == "statusPowerUp" ? "powerUpStrength" : "powerDownStrength"));
                    else {
                        const QString key = owner.name == "recovery" ? QString("recoveryRate")
                            : owner.name == "fatigue" ? QString("fatigueRate")
                            : owner.name.startsWith("deployment") ? QString("deploymentLimit")
                            : owner.name == "trainingXp" ? QString("trainingBonus")
                            : owner.name == "resistance" ? QString("resistanceStrength")
                            : owner.name;
                        applyCompiledGameRule(owner.name, rules.value(key), bytes);
                    }
                } else bytes = owner.compiledRecovery ? compileStatusRecovery(owner, compiler, directory) : owner.data
                    ? compiler.compileData(owner.expected, directory, "rule_" + owner.name)
                    : compiler.assembleOwner(owner.source, directory, "rule_" + owner.name,
                                             owner.address, owner.symbols, true);
                if (bytes.size() != owner.size || (!owner.expected.isEmpty() && bytes != owner.expected))
                    throw Error("Compiled game rule exceeds or differs from its authored allocation: " + owner.name);
                image.replace(owner.offset, owner.size, bytes);
                result.report << "Compiled " + owner.name + " rule within its original allocation";
            }
            const auto reopenedRules = GameRules::load(Rom::fromBytes(image));
            if (reopenedRules.json() != p.tools()->gameRules().json())
                throw Error("Rebuilt game rules differ from the project");
            for (const auto &rule : GameRules::definitions())
                if (p.tools()->gameRules().value(rule.key) != p.tools()->gameRules().loaded(rule.key) &&
                    !reopenedRules.unavailable(rule.group).isEmpty())
                    throw Error("Rebuilt game rule failed authentication: " + rule.label);
        }
    }, exportOwners("game-rules"));
    exportPlan.add("mission-tables", {"class-runtime", "shops", "game-rules", "maps"}, [&](QByteArray &image) {
        if (!missionTables.isEmpty()) {
            if (!missionTableAddress) throw Error("Expanded mission tables were not allocated");
            MissionTables::linkRuntime(image, missionTableAddress);
            result.report << "Linked expanded mission, battlefield and world resource tables";
        }
    }, exportOwners("mission-tables"));
    exportPlan.add("army-capacity", {"mission-tables", "body-visual-policy", "scenarios", "shops"}, [&](QByteArray &image) {
        if(capacityRuntime) {
            auto runtime = *capacityRuntime;
            if (p.dayNightTransforms().modified()) {
                // day-night-transforms replaces stage_update_day_night_class_forms and func_0007e2e4 directly
                // against the expanded CapacityPlacement symbols; omit overlapping capacity
                // instruction patches so CapacityPlacement::read stays authentic.
                auto dropOwner = [&](quint32 base, quint32 size) {
                    for (auto at = base; at < base + size; at += 4) {
                        runtime.expected.remove(at);
                        runtime.words.remove(at);
                    }
                };
                dropOwner(DayNightTransforms::ownerOffset, DayNightTransforms::ownerSize);
                dropOwner(DayNightTransforms::worldCleanupOffset, DayNightTransforms::worldCleanupSize);
            }
            image=installCapacityRuntime(Rom::fromBytes(image),runtime,
                                               CapacityPlacement::read(p.runtimeRom()));
            result.report<<"Compiled 30 enemy/allied squad slots and a separate temporary encounter slot; retained the 99-character player roster, all 30 organized player squads and 32 KB battery saves.";
        }
    }, exportOwners("army-capacity"));
    exportPlan.add("weapon-status", {"army-capacity", "game-rules"}, [&](QByteArray &image) {
        BuildResult staged{image, {}};
        rebuildWeaponStatus(p, compiler, directory, staged);
        image = std::move(staged.image);
        result.report += staged.report;
    }, exportOwners("weapon-status"));
    exportPlan.add("weapon-types", {"army-capacity", "class-runtime", "shops"}, [&](QByteArray &image) {
        BuildResult staged{image, {}};
        rebuildWeaponTypes(p, compiler, directory, staged);
        image = std::move(staged.image);
        result.report += staged.report;
    }, exportOwners("weapon-types"));
    exportPlan.add("attack-references", {"army-capacity", "high-attack", "body-visual-policy", "class-runtime"}, [&](QByteArray &image) {
        if (relocateAttacks) {
            const auto placement = AttackPlacement::read(Rom::fromBytes(image));
            if (!placement) throw Error("Missing compiled attack allocation");
            image = installAttackReferences(Rom::fromBytes(image), *placement);
            result.report << QString("Compiled %1 attack records and independent names into permanent storage")
                                 .arg(p.attacks()->entries().size() - 1);
        }
    }, exportOwners("attack-references"));
    exportPlan.add("name-tables", {"class-runtime", "records"}, [&](QByteArray &image) {
        reporter.stage(5, "Finishing world map and game code");
        if(p.nameTables() && p.nameTables()->modified()) {
            reporter.activity("Building name tables");
            image=p.nameTables()->rebuild(image,[&](const QByteArray &bytes,const QString &name) {
                return compiler.compileData(bytes,directory,name);
            });
            result.report << "Compiled random-name lists and consumable names";
        }
    }, exportOwners("name-tables"));
    exportPlan.add("accepted-baseline", {"attack-references", "name-tables"}, [&](QByteArray &image) {
        if (p.rom().revision() == 0) {
            const auto coverage = applyAcceptedRom(image);
            result.report << QString("Applied the accepted C baseline: %1 code regions and %2 read-only regions; retained %3 modified regions")
                                 .arg(coverage.codeRegions).arg(coverage.dataRegions).arg(coverage.retainedRegions);
        }
    }, exportOwners("accepted-baseline"));
    exportPlan.add("day-night-transforms", {"army-capacity", "class-runtime", "accepted-baseline"}, [&](QByteArray &image) {
        if (p.rom().revision() == 0 && p.dayNightTransforms().modified()) {
            const quint32 capacityBase = capacityRuntime ? capacityRuntime->base : 0u;
            const auto built = buildDayNightRuntime(p.dayNightTransforms(), capacityBase, compiler, directory);
            image.replace(DayNightTransforms::ownerOffset, DayNightTransforms::ownerSize, built.stageOwner);
            image.replace(DayNightTransforms::worldCleanupOffset, DayNightTransforms::worldCleanupSize, built.worldCleanupOwner);
            result.report << QString("Compiled %1 day/night class transformation rule(s) into stage and world-map cleanup")
                                 .arg(p.dayNightTransforms().rules().size());
        }
    }, exportOwners("day-night-transforms"));
    exportPlan.add("world-map", {"accepted-baseline"}, [&](QByteArray &image) {
        if (p.campaignMap()) {
            image = p.campaignMap()->rebuild(image);
        }
    }, exportOwners("world-map"));
    exportPlan.add("world-map-runtime", {"world-map", "events", "day-night-transforms"}, [&](QByteArray &image) {
        if(!p.rom().revision())image = rebuildCampaignRuntime(p,image,compiler,directory);
    }, exportOwners("world-map-runtime"));
    exportPlan.add("event-gates", {"class-runtime", "world-map-runtime"}, [&](QByteArray &image) {
        if (retailEventGates || priorEventGates) {
            linkRetailEventGateRuntime(image, eventGateBridge, p.rom());
            result.report << (retailEventGates ? "Linked editable conditions into original event branches"
                                             : "Restored the native event dispatcher after removing custom conditions");
        }
    }, exportOwners("event-gates"));
    exportPlan.add("campaign-start", {"class-runtime", "event-gates"}, [&](QByteArray &image) {
        if(campaignBridge||priorCampaign)linkNewCampaignRuntime(image,campaignBridge,p.rom());
    }, exportOwners("campaign-start"));
    exportPlan.add("mission-runtime", {"army-capacity", "mission-tables", "game-rules", "campaign-start"}, [&](QByteArray &image) {
        if (needsMissionRuntime && !missionRuntime)
            throw Error("The authored mission runtime was not allocated");
        image = linkMissionRuntime(Rom::fromBytes(image), p,
                                          missionRuntime.value_or(MissionRuntimeBuild{}), compiler, directory);
        if (customMissionVictory) {
            result.report << "Compiled native victory checks for independently created scenarios";
        }
        if (needsMissionRuntime)
            result.report << "Linked authored mission victory returns to the world map";
    }, exportOwners("mission-runtime"));
    exportPlan.add("battlefield-loaders", {"class-runtime", "mission-tables", "mission-runtime"}, [&](QByteArray &image) {
        if (!battlefieldModels.isEmpty()) {
            if (!battlefieldModelAddress) throw Error("Independent battlefield model table was not allocated");
            BattlefieldClone::linkRuntime(image, battlefieldModelAddress);
            result.report << "Linked independent battlefield models to the native resource loaders";
        }
    }, exportOwners("battlefield-loaders"));
    exportPlan.add("battlefield-metadata", {"battlefield-loaders", "maps"}, [&](QByteArray &image) {
        if (!p.rom().revision()) {
            image = writeScenarioBattlefields(Rom::fromBytes(image), p.scenarioBattlefields());
            if (!p.scenarioBattlefields().isEmpty())
                result.report << "Preserved independent battlefield snapshots and scenario identities";
        }
    }, exportOwners("battlefield-metadata"));
    exportPlan.add("deleted-content", {"battlefield-metadata"}, [&](QByteArray &image) {
        if (image != p.rom().bytes() || p.deletedContent()!=readDeletedContent(p.rom()))
            image=writeDeletedContent(image,p.deletedContent());
    }, exportOwners("deleted-content"));
    exportPlan.add("cursor-boundaries", {"class-runtime", "battlefield-metadata"}, [&](QByteArray &image) {
        if(cursorBoundary){cursorBoundary->install(image);result.report << "Compiled ground-projected cursor limits for edited battlefield boundaries";}
    }, exportOwners("cursor-boundaries"));
    exportPlan.add("movement", {"class-runtime", "army-capacity", "mission-tables", "game-rules", "cursor-boundaries"}, [&](QByteArray &image) {
        if(movementPlacement){installMovementRuntime(image,*movementPlacement);result.report << "Compiled movement types, terrain costs, speeds and squad priorities";}
    }, exportOwners("movement"));
    exportPlan.add("scene-logic", {"class-runtime", "event-gates", "campaign-start"}, [&](QByteArray &image) {
        if(sceneLogicEntry||priorSceneLogic){installSceneLogicRuntime(image,p.rom(),sceneLogicEntry);result.report << "Linked cutscene choices to saved story flags";}
    }, exportOwners("scene-logic"));
    configureExportComposition(exportPlan);
    exportPlan.compose("movement", "class-runtime", [&](const QByteArray &) {
        ExportPlan::Ranges ranges;
        if (movementPlacement) {
            const auto &movement = *movementPlacement;
            for (quint32 i = 0; i < movement.patchCount; ++i) {
                const qsizetype start = movement.offset + movement.patches + i * 12 + 4;
                ranges.append({start,start+4}); // Saved pre-install instruction only.
            }
        }
        return ranges;
    });
    exportPlan.compose("mission-tables", "class-runtime", [&](const QByteArray &image) {
        ExportPlan::Ranges ranges;
        if (missionTableAddress) {
            const auto placement = ClassPlacement::read(Rom::fromBytes(image));
            if (!placement) throw Error("Mission tables require the prepared class allocation");
            const auto start = qsizetype(placement->dataRomOffset) + missionTableAddress - placement->layout.indexBase;
            ranges.append({start, start + missionTables.size()});
        }
        return ranges;
    });
    QVector<QPair<qsizetype, QByteArray>> preUserPatchSnapshots;
    addUserPatches(exportPlan, p.codePatches(), compiler, directory, result.report, p.rom().bytes(),
                   &preUserPatchSnapshots);
    result.image = exportPlan.run(stepInventory);
    compiler.verifyProjectModules(result.report);
    result.report << QString("Checked write ownership across %1 changed export steps").arg(exportPlan.changedSteps());
    reporter.stage(6, "Verifying ROM");
    reporter.activity("Updating checksum and reopening the rebuilt ROM");
    Rom::updateChecksum(result.image);
    const auto userRanges = enabledUserPatchRanges(p.codePatches());
    auto verifyReopenedImage = [&](const QByteArray &candidateBytes) {
        auto reopened = Project::fromRom(Rom::fromBytes(candidateBytes), p.catalog());
        if (hasUserExt && !UserExtensionPlacement::read(reopened.rom()))
            throw Error("Exported User Expansion Pak descriptor failed readback");
        if (!hasUserExt && priorUserExt && UserExtensionPlacement::read(reopened.rom()))
            throw Error("Removed User Expansion Pak descriptor remained active");
        if (!p.rom().revision() && reopened.movementTypes().json() != p.movementTypes().json())
            throw Error("Exported movement types differ from the project");
        if (reopened.scenarioBattlefields() != p.scenarioBattlefields())
            throw Error("Exported custom battlefield snapshots differ from the project");
        if (!p.rom().revision()) {
            // Recheck even tools the user never opened: another feature must not
            // silently disable an existing setting or damage an original owner.
            const auto intended = p.tools() ? *p.tools() : ToolSettings::load(p.rom());
            reopened.loadTools();
            intended.validateExport(*reopened.tools());
        }
        if (p.nameTables()) {
            reopened.loadNameTables();
            for (int pool = 0; pool < 3; ++pool) {
                if (reopened.nameTables()->randomCount(pool) != p.nameTables()->randomCount(pool))
                    throw Error("Exported random-name count differs from the project");
                for (int id = 0; id < p.nameTables()->randomCount(pool); ++id)
                    if (reopened.nameTables()->randomName(pool, id) !=
                        p.nameTables()->randomName(pool, id))
                        throw Error("Exported random name differs from the project");
            }
            for (int id = 1; id < 45; ++id)
                if (reopened.record(Table::Consumables, id).name !=
                    p.record(Table::Consumables, id).name)
                    throw Error("Exported consumable name differs from the project");
        }
        if (reopened.deletedContent() != p.deletedContent())
            throw Error("Exported deleted entries differ from the project");
        if (p.campaignMap()) {
            reopened.loadCampaignMap();
            if (reopened.campaignMap()->backgroundBytes() != p.campaignMap()->backgroundBytes() ||
                reopened.campaignMap()->iconCatalog() != p.campaignMap()->iconCatalog() ||
                reopened.campaignMap()->iconAssignments() != p.campaignMap()->iconAssignments())
                throw Error("Exported world-map artwork differs from the project");
            for (int id = 1; id <= CampaignMap::nodeCount; ++id)
                if (reopened.campaignMap()->position(id) != p.campaignMap()->position(id) ||
                    reopened.campaignMap()->name(id) != p.campaignMap()->name(id))
                    throw Error("Exported world-map node differs from the project");
            for (int id = 1; id <= p.campaignMap()->totalRoads(); ++id)
                if (reopened.campaignMap()->road(id) != p.campaignMap()->road(id) ||
                    reopened.campaignMap()->roadDots(id) != p.campaignMap()->roadDots(id))
                    throw Error("Exported world-map road differs from the project");
        }
        if (relocateAttacks &&
            (!reopened.attacks() || reopened.attacks()->json() != p.attacks()->json()))
            throw Error("Exported attacks differ from the project");
        if (reopened.weaponTypes().names() != p.weaponTypes().names())
            throw Error("Exported weapon type names differ from the project");
        if (p.world()) {
            reopened.loadWorld();
            if (reopened.world()->json() != p.world()->json())
                throw Error("Exported site and treasure data differ from the project");
        }
        if (p.scenarios()) {
            reopened.loadScenarios();
            if (reopened.scenarios()->json() != p.scenarios()->json())
                throw Error("Exported scenarios differ from the project");
        }
        if (p.encounters()) {
            reopened.loadEncounters();
            if (reopened.encounters()->json() != p.encounters()->json())
                throw Error("Exported encounters differ from the project");
        }
        if (p.consumableEffects()) {
            reopened.loadConsumableEffects();
            if (reopened.consumableEffects()->json() != p.consumableEffects()->json())
                throw Error("Exported consumable effects differ from the project");
        }
        if (p.shops()) {
            reopened.loadShops();
            if (reopened.shops()->json() != p.shops()->json())
                throw Error("Exported shop stock differs from the project");
        }
        if (p.promotion()) {
            reopened.loadPromotion();
            if (reopened.promotion()->json() != p.promotion()->json())
                throw Error("Exported promotion data differs from the project");
        }
        if (!p.textBanks().isEmpty()) {
            reopened.loadTexts();
            for (auto bank = p.textBanks().begin(); bank != p.textBanks().end(); ++bank)
                if (reopened.textBanks().value(bank.key()).serialized() != bank->serialized())
                    throw Error("Exported descriptions differ from project");
        }
        for (auto table : {Table::Classes, Table::Items, Table::Consumables})
            for (int row = 0; row < p.records(table).size(); ++row)
                if (((table == Table::Classes && relocateClasses) ||
                     (table == Table::Items && relocateItems))
                        ? (reopened.record(table, row).bytes.sliced(4) !=
                               p.record(table, row).bytes.sliced(4) ||
                           (table == Table::Classes
                                ? reopened.classNameBytes(row) != p.classNameBytes(row)
                                : reopened.itemNameBytes(row) != p.itemNameBytes(row)))
                        : reopened.record(table, row).bytes != p.record(table, row).bytes)
                    throw Error("Export reopen differs from the project");
        if (relocateClasses && reopened.personalNames().json() != p.personalNames().json())
            throw Error("Reopened personal-name assignments differ from the project");
        if (avatarEdits) {
            const auto actual = AvatarLibrary::load(reopened.rom());
            const auto actualClasses = reopened.classData(), intended = p.classData();
            for (int id = 0; id < intended.entries().size(); ++id) {
                if (actualClasses.entries()[id].appearance.mid(4) !=
                    intended.entries()[id].appearance.mid(4))
                    throw Error("Portrait export changed the Army appearance bytes");
                for (int selector = 0; selector < 2; ++selector)
                    if (actual.words(u16(actualClasses.entries()[id].appearance, selector * 2)) !=
                        p.avatarArtwork()->words(intended, id, selector))
                        throw Error("Reopened portrait selector differs from the project");
            }
        }
        if (armyRoutes) {
            const auto actual = reopened.classData(), intended = p.classData();
            for (int id = 0; id < intended.entries().size(); ++id)
                if (actual.entries()[id].appearance.mid(4) !=
                    intended.entries()[id].appearance.mid(4))
                    throw Error("Reopened Army class selectors differ from the project");
            result.report << "Rebuilt Army class selectors with the source-built appearance table";
        }
    };
    if (userRanges.isEmpty()) {
        verifyReopenedImage(result.image);
    } else {
        try {
            verifyReopenedImage(result.image);
        } catch (const Error &reopenErr) {
            // Enabled low-level user patches may intentionally modify in-place code or tables
            // authenticated by reverse-reopen domain readers. Verify all structured domains
            // with non-composed user-patch spans masked back to source ROM bytes.
            QByteArray unpatched = result.image;
            if (!preUserPatchSnapshots.isEmpty()) {
                for (int i = preUserPatchSnapshots.size() - 1; i >= 0; --i) {
                    const auto &[at, orig] = preUserPatchSnapshots[i];
                    if (at >= 0 && at + orig.size() <= unpatched.size())
                        unpatched.replace(at, orig.size(), orig);
                }
            } else {
                for (const auto &r : userRanges) {
                    if (r.begin >= 0 && r.end > r.begin && r.end <= p.rom().bytes().size() &&
                        r.end <= unpatched.size())
                        unpatched.replace(r.begin, r.end - r.begin,
                                          p.rom().bytes().mid(r.begin, r.end - r.begin));
                }
            }
            Rom::updateChecksum(unpatched);
            verifyReopenedImage(unpatched);
            result.report << QString("Verified structured domains cleanly; user patch span bypassed "
                                     "reverse-reopen reader (%1)")
                                 .arg(QString::fromUtf8(reopenErr.what()));
        }
    }
    result.report << "Reopened every class, equipment and consumable record; CIC-6102 checksum "
                     "updated when required";
    if (compiler.reusedUnits() || compiler.compiledUnits())
        result.report << QString("Reused %1 unchanged C units; compiled %2 C units. ROM checks ran normally.")
                             .arg(compiler.reusedUnits()).arg(compiler.compiledUnits());
    reporter.verified();
    return result;
}
void exportRom(const Project &p, const BuildResult &result, const QString &path,
               const BuildProgressCallback &progress) {
    if (progress) progress({7, "Saving ROM", "Writing " + QFileInfo(path).fileName(),
                            {"Saving " + path}});
    auto source = QFileInfo(p.rom().sourcePath()).canonicalFilePath();
    auto output = QFileInfo(path).canonicalFilePath();
    if (!source.isEmpty() && (output == source || QFileInfo(path).absoluteFilePath().compare(
                                                      source, Qt::CaseInsensitive) == 0))
        throw Error("Choose an output path different from the source ROM");
    atomicWrite(path, p.rom().serialize(result.image));
    if (progress) progress({BuildProgress::stageCount, "ROM exported", "Saved " + path,
                            {"ROM saved successfully"}, 1, 1});
}
} // namespace lordly
