#include "rebuild/elf_linker.h"
#include "rebuild/compiler.h"
#include "rebuild/elf_references.h"
#include "rebuild/tu_patch_compiler.h"
#include "engine/project.h"
#include "engine/rom.h"
#include "engine/user_extension.h"
#include <QByteArray>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QtTypes>
#include <algorithm>

namespace lordly {
QByteArray readBuildFile(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        throw Error("Cannot read " + path + ": " + file.errorString());
    auto result = file.readAll();
    if (result.size() != file.size())
        throw Error("Incomplete file read: " + path);
    return result;
}

void writeTempFile(const QString &path, const QByteArray &bytes) {
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate) || file.write(bytes) != bytes.size())
        throw Error("Cannot write " + path + ": " + file.errorString());
}

void Compiler::run(const QString &tool, const QStringList &args, const QString &directory) const {
    QProcess p;
    p.setWorkingDirectory(directory);
    p.setProcessChannelMode(QProcess::MergedChannels);
    p.setProcessEnvironment(cleanEnv_);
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
int elfSectionHeader(const QByteArray &elf, const QByteArray &name) {
    const int header = findElfSectionHeader(elf, name);
    if (header < 0)
        throw Error("Missing ELF section: " + QString::fromLatin1(name));
    return header;
}
QByteArray elfSectionBytes(const QByteArray &elf, const QByteArray &name) {
    const int header = elfSectionHeader(elf, name);
    const auto offset = u32(elf, header + 16), size = u32(elf, header + 20);
    if (quint64(offset) + size > quint64(elf.size())) throw Error("ELF section outside file");
    return elf.mid(offset, size);
}

void projectTuObject(QByteArray &object, const QJsonObject &plan) {
    // compile-producer limits these writes to ELF headers, relocations and
    // symbol records, including absolute BSS and COMMON definitions.
    for (const auto &v : plan["metadata"].toArray()) {
        const auto row = v.toArray();
        const int at = row.at(0).toInt(-1);
        const auto data = QByteArray::fromHex(row.at(1).toString().toLatin1());
        if (at < 0 || at > object.size()) throw Error("Invalid TU projection");
        object.replace(at, data.size(), data);
    }
}

QByteArray extractTuPart(const QByteArray &linked, const QJsonObject &plan,
                         const QJsonObject &part, const QString &symbol) {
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
}

QByteArray Compiler::compileAtLayout(const QByteArray &source, const QString &directory,
                                     const QString &name, quint32 address, const QString &section,
                                     const QMap<QString, QByteArray> &headers,
                                     const QMap<QString, quint32> &symbols,
                                     bool inlineReadOnlyData, const QJsonObject &fixedLayout,
                                     const QString &tuIncludes, quint32 retailRomStart) const {
    if (bindingObserver_ && section == ".text") bindingObserver_(address, retailRomStart, symbols);
    const auto step = [&](int completed) {
        if (activity_) activity_("Compiling " + name, completed, fixedLayout.isEmpty() ? 5 : 4);
    };
    step(0);
    static const QRegularExpression validName(QStringLiteral("^[a-zA-Z_][a-zA-Z0-9_]*$"));
    static const QRegularExpression validHeaderName(QStringLiteral("^[a-zA-Z_][a-zA-Z0-9_/-]*\\.h$"));
    if (!validName.match(name).hasMatch())
        throw Error("Invalid source unit name");
    if (section != ".text" && section != ".data")
        throw Error("Unsupported compiler output section");
    if (inlineReadOnlyData && section != ".text")
        throw Error("Inline constants require an executable module");
    for (auto it = headers.cbegin(); it != headers.cend(); ++it) {
        if (!validHeaderName.match(it.key()).hasMatch())
            throw Error("Invalid source header name");
    }
    QByteArray bindings;
    for (auto it = symbols.cbegin(); it != symbols.cend(); ++it) {
        if (!validName.match(it.key()).hasMatch())
            throw Error("Invalid linked symbol name");
        bindings += QString("%1 = 0x%2;\n").arg(it.key()).arg(it.value(), 0, 16).toLatin1();
    }
    if (!QDir().mkpath(directory))
        throw Error("Cannot create build directory");
    QDir dir(directory);
    const auto input = dir.absoluteFilePath(name + ".c");
    const auto preprocessed = dir.absoluteFilePath(name + ".i");
    const auto assembly = dir.absoluteFilePath(name + ".compiler.s");
    const auto object = dir.absoluteFilePath(name + ".o");
    const auto script = dir.absoluteFilePath(name + ".ld");
    const auto elf = dir.absoluteFilePath(name + ".elf");
    const auto binary = dir.absoluteFilePath(name + ".bin");

    QStringList flags = {
        "-quiet",     "-O2", "-meb",     "-mips3",        "-mgp32",       "-mfp32",
        "-G",         "0",   "-fno-PIC", "-mno-abicalls", "-fno-builtin", "-funsigned-char",
        preprocessed, "-o",  assembly};
    const QStringList assemble = {
        "-G", "0", "-mips3", "-mabi=32", "-force-n64align", "-EB", "-o", object, assembly};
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
    const bool wordAligned = !tuIncludes.isEmpty() || !fixedLayout.isEmpty() || name.startsWith("lc_user_") ||
                             name.startsWith("battle_") || name.startsWith("display_") || name == "experience_owner" || name == "lc_pak_import" ||
                             name == "lc_pak_export" || name == "day_night_transforms" ||
                             name == "world_day_night_cleanup";
    const auto recipe = QJsonDocument(QJsonObject{
        {"name", name}, {"cc1", command(flags)}, {"as", command(assemble)},
        {"ld", command(link)}, {"objcopy", command(extract)},
        {"script", QString::fromLatin1(linkScript)}, {"fixedLayout", fixedLayout},
        {"textAlign", wordAligned ? 4 : 16}
    }).toJson(QJsonDocument::Compact);

    QStringList artifacts = {".compiler.s", ".o", ".elf"};
    if (fixedLayout.isEmpty()) artifacts << ".bin";

    auto hasDynamicCppTokens = [](const QByteArray &text) {
        if (text.contains("__DATE__") || text.contains("__TIME__") ||
            text.contains("__TIMESTAMP__") || text.contains("__FILE__") ||
            text.contains(".incbin") || text.contains(".include"))
            return true;
        static const QRegularExpression unsafeInclude(
            QStringLiteral("#\\s*include\\s*[\"<](?:[^\">]*\\.\\.|[A-Za-z]:|/|\\\\)"));
        return text.contains("include") && unsafeInclude.match(QString::fromLatin1(text)).hasMatch();
    };
    QByteArray tuDigest;
    bool canUseRawKey = true;
    if (!tuIncludes.isEmpty()) {
        tuDigest = acceptedTuHeadersDigest(tuIncludes);
        if (tuDigest.isEmpty())
            canUseRawKey = false;
    }
    if (canUseRawKey && hasDynamicCppTokens(source))
        canUseRawKey = false;
    if (canUseRawKey) {
        for (auto it = headers.cbegin(); it != headers.cend(); ++it) {
            if (hasDynamicCppTokens(it.value())) {
                canUseRawKey = false;
                break;
            }
        }
    }

    auto runPreprocess = [&]() -> QByteArray {
        writeTempFile(input, source);
        QTemporaryDir headerDirectory(dir.absoluteFilePath(name + "_headers_XXXXXX"));
        if (!headerDirectory.isValid())
            throw Error("Cannot create source header directory");
        QDir includes(headerDirectory.path());
        for (auto it = headers.cbegin(); it != headers.cend(); ++it) {
            if (!QDir().mkpath(QFileInfo(includes.absoluteFilePath(it.key())).absolutePath()))
                throw Error("Cannot create source header folder");
            writeTempFile(includes.absoluteFilePath(it.key()), it.value());
        }
        // The executable runs on Windows; its input describes the N64 target.
        // Suppress host include paths and host predefined platform macros.
        QStringList cpp = {"-P", "-undef", "-nostdinc", "-D__mips=3", "-D__mips__", "-D_MIPSEB",
                           "-D__MIPSEB__", "-I-", "-I", includes.absolutePath()};
        if (!tuIncludes.isEmpty())
            cpp << "-I" << tuIncludes + "/include" << "-I" << tuIncludes + "/include/game"
                << "-I" << tuIncludes;
        run("cpp.exe", cpp << input << preprocessed, directory);
        step(1);
        return readBuildFile(preprocessed);
    };

    QByteArray cacheKey;
    QMap<QString, QByteArray> cached;
    if (canUseRawKey) {
        QCryptographicHash rawHash(QCryptographicHash::Sha256);
        rawHash.addData(QByteArrayView("LCRAWCPP1\0", 10));
        rawHash.addData(QByteArray::number(source.size()) + ":");
        rawHash.addData(source);
        rawHash.addData("\0HDRS:" + QByteArray::number(headers.size()) + "\0");
        for (auto it = headers.cbegin(); it != headers.cend(); ++it) {
            const QByteArray k = it.key().toUtf8();
            rawHash.addData(QByteArray::number(k.size()) + ":" + k + "=");
            rawHash.addData(QByteArray::number(it.value().size()) + ":");
            rawHash.addData(it.value());
            rawHash.addData(QByteArrayView("\0", 1));
        }
        rawHash.addData("\0TU:" + tuDigest);
        cacheKey = cache_.key(rawHash.result(), recipe);
        cached = cache_.load(cacheKey, artifacts);
    } else {
        const auto resolvedSource = runPreprocess();
        cacheKey = (resolvedSource.contains(".incbin") || resolvedSource.contains(".include"))
            ? QByteArray{} : cache_.key(resolvedSource, recipe);
        cached = cache_.load(cacheKey, artifacts);
    }

    const bool reused = !cached.isEmpty();
    if (reused) {
        for (auto it = cached.cbegin(); it != cached.cend(); ++it)
            writeTempFile(dir.absoluteFilePath(name + it.key()), it.value());
        if (activity_) activity_("Reusing unchanged " + name, 4, fixedLayout.isEmpty() ? 5 : 4);
    } else {
        if (canUseRawKey) {
            const auto resolvedSource = runPreprocess();
            if (resolvedSource.contains(".incbin") || resolvedSource.contains(".include"))
                cacheKey.clear();
        }
        writeTempFile(script, linkScript);
        run("cc1.exe", flags, directory);
        step(2);
        if (name.startsWith("lc_user_")) {
            const auto listing = QString::fromLatin1(readBuildFile(assembly));
            const QRegularExpression external("\\.(?:include|incbin|macro|irp|irpc|altmacro|mri|rept|appfile|list)(?:\\s|$)", QRegularExpression::CaseInsensitiveOption);
            if (external.match(listing).hasMatch() || listing.contains("#APP"))
                throw Error("Use an assembly patch for handwritten instructions. File-reading assembler directives are unsupported.");
        }
        run("mips-kmc-elf-as.exe", assemble, directory);
        step(3);
        if (wordAligned) {
            auto bytes = readBuildFile(object);
            // Original functions may begin at any word; keep their exact instructions.
            put32(bytes, elfSectionHeader(bytes, ".text") + 32, 4);
            if (!tables.isEmpty()) {
                const auto rodata = elfSectionHeader(bytes, ".rodata");
                if (u32(bytes, rodata + 4) != 1)
                    throw Error("Expected PROGBITS read-only data section: " + name);
                put32(bytes, rodata + 8, 2);
                put32(bytes, rodata + 32, 4);
            }
            writeTempFile(object, bytes);
        }
        run("mips-kmc-elf-ld.exe", link, directory);
    }
    const auto remember = [&] {
        if (reused || cacheKey.isEmpty()) return;
        QMap<QString, QByteArray> files;
        for (const auto &suffix : artifacts)
            files[suffix] = readBuildFile(dir.absoluteFilePath(name + suffix));
        cache_.store(cacheKey, files);
    };
    if (!fixedLayout.isEmpty()) {
        const auto linked = readBuildFile(elf);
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
                    (!fixedLayout["rebuildTables"].toBool() &&
                     sha256(data.mid(offset, length)) != table["sha256"].toString().toLatin1()))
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
    return readBuildFile(binary);
}

CompiledModule readLinkedModule(const QString &directory, const QString &name, quint32 address,
                                const QByteArray &bytes, const QMap<QString, quint32> &symbols,
                                bool inlineReadOnlyData, bool verifiedTables) {
    CompiledModule result{bytes, address, {}};
    const auto elf = readBuildFile(QDir(directory).filePath(name + ".elf"));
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
            if (verifiedTables)
                result.bytes = contents(header); // compileAtLayout already checked extent and padding.
            if (textIndex >= 0 || u32(header, 12) != address || contents(header) != result.bytes)
                throw Error("Linked text does not match the extracted module");
            textIndex = index;
        } else if (verifiedTables && label == ".rodata") {
            continue; // Authenticated against the original table by compileAtLayout.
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
        readMipsAddressReferences(readBuildFile(QDir(directory).filePath(name + ".o")), result, symbols);
    return result;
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
    writeTempFile(input, source);
    QTemporaryDir headerDirectory(dir.absoluteFilePath(name + "_headers_XXXXXX"));
    if (!headerDirectory.isValid())
        throw Error("Cannot create source header directory");
    QDir includes(headerDirectory.path());
    for (auto it = headers.begin(); it != headers.end(); ++it) {
        if (!QRegularExpression("^[a-zA-Z_][a-zA-Z0-9_/-]*\\.h$").match(it.key()).hasMatch())
            throw Error("Invalid source header name");
        if (!QDir().mkpath(QFileInfo(includes.absoluteFilePath(it.key())).absolutePath()))
            throw Error("Cannot create source header folder");
        writeTempFile(includes.absoluteFilePath(it.key()), it.value());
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
        const auto listing = QString::fromLatin1(readBuildFile(assembly));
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
        auto objBytes = readBuildFile(object);
        put32(objBytes, elfSectionHeader(objBytes, ".text") + 32, 4);
        for (auto it = dataSectionAddresses.cbegin(); it != dataSectionAddresses.cend(); ++it) {
            const int secHdr = findElfSectionHeader(objBytes, it.key().toLatin1());
            if (secHdr >= 0) {
                put32(objBytes, secHdr + 8, u32(objBytes, secHdr + 8) | 2U);
                put32(objBytes, secHdr + 32, 4);
            }
        }
        writeTempFile(object, objBytes);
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
    writeTempFile(script, linkScript);
    run("mips-kmc-elf-ld.exe", {"-EB", "-m", "elf32bmip", "-T", script, "-o", elfPath, object},
        directory);
    const auto elf = readBuildFile(elfPath);
    CompiledModule result;
    result.address = address;
    result.bytes = elfSectionBytes(elf, ".text");
    writeTempFile(binary, result.bytes);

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
    result.addressReferences = readMipsAddressReferences(readBuildFile(object), result, symbols);
    return result;
}


void readExpansionSymbols(CompiledModule &result, const QByteArray &elf, const QString &name,
                          bool assemblyInput) {
    const auto address = result.address;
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
}
} // namespace lordly
