#include "rebuild/compiler.h"
#include "rebuild/elf_linker.h"
#include "rebuild/user_patches.h"
#include "engine/project.h"
#include "engine/rom.h"
#include <QByteArray>
#include <QChar>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QRegularExpression>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QtTypes>
#include <algorithm>
#include <cstdlib>
#include <functional>
#include <utility>

namespace lordly {
Compiler::Compiler(QString toolsRoot, std::function<void(const QString &, int, int)> activity, QString nativeRoot)
    : root_(QDir(std::move(toolsRoot)).absolutePath()), nativeRoot_(std::move(nativeRoot)),
      activity_(std::move(activity)) {}
void Compiler::authenticate() const {
    const auto manifest = readBuildFile(":/rebuild/toolchain.json");
    auto pins = QJsonDocument::fromJson(manifest)
                    .object()
                    .value("tools")
                    .toObject();
    if (pins.isEmpty())
        throw Error("Missing compiler authentication manifest");
    for (auto it = pins.begin(); it != pins.end(); ++it) {
        auto actual = QString::fromLatin1(sha256(readBuildFile(QDir(root_).filePath(it.key()))));
        if (actual != it.value().toString())
            throw Error("Unrecognized N64 toolchain file: " + it.key());
    }
    cache_.enable(manifest);
}

QByteArray Compiler::compile(const QByteArray &source, const QString &directory,
                             const QString &name, quint32 address, const QString &section,
                             const QMap<QString, QByteArray> &headers,
                             const QMap<QString, quint32> &symbols,
                             bool inlineReadOnlyData) const {
    return compileAtLayout(source, directory, name, address, section, headers, symbols,
                           inlineReadOnlyData, {});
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
    const auto bytes = compile(source, directory, name, address, ".text", headers, symbols, inlineReadOnlyData);
    auto result = readLinkedModule(directory, name, address, bytes, symbols, inlineReadOnlyData);
    recordModule(result);
    return result;
}
QByteArray CompiledModule::fitOwner(qsizetype size) const {
    if (size < 0 || size < functionExtent || !functionExtent)
        throw Error(QString("Compiled function at 0x%1 requires %2 bytes in a %3-byte owner")
                        .arg(address, 8, 16, QChar('0')).arg(functionExtent).arg(size));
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

void observeLinkBindings(const Compiler::BindingObserver &observer, quint32 address,
                         const QByteArray &source, QMap<QString, quint32> symbols) {
    if (!observer) return;
    // These two assignments are implicit in the assembly and extension link scripts.
    if (source.contains("FAMILY_LOOKUP")) symbols["army_org_get_class_change_family"] = 0x801cf2f0;
    if (source.contains("CHECK_CHANGE")) symbols["army_org_can_change_class"] = 0x801d2358;
    observer(address, 0, symbols);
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
    observeLinkBindings(bindingObserver_, address, source, localSymbols);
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
    const auto out = readBuildFile(binary);
    if (name.startsWith("lc_user_"))
        verifyNoAccidentalZeroJumps(out, explicitZeroJump, hasDataDirectives);
    return out;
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
        const auto listing = QString::fromLatin1(readBuildFile(assembly));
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

    observeLinkBindings(bindingObserver_, address, source, localSymbols);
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
    result.bytes = readBuildFile(binary);
    if (assemblyInput)
        verifyNoAccidentalZeroJumps(result.bytes, explicitZeroJump, hasDataDirectives);
    while (result.bytes.size() % 16)
        result.bytes.append(char(0));
    if (result.bytes.isEmpty())
        throw Error("Expansion Pak module produced an empty binary: " + name);
    result.functionExtent = quint32(result.bytes.size());

    readExpansionSymbols(result, readBuildFile(elfPath), name, assemblyInput);
    return result;
}
} // namespace lordly
