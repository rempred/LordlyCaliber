#include "rebuild/user_patches.h"
#include "engine/user_extension.h"
#include <QDir>
#include <QJsonArray>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#include <cmath>
#include <limits>

namespace lordly {
namespace {
qint64 number(const QJsonObject &o, const QString &key, qint64 high) {
    const auto v = o.value(key);
    qint64 n = -1;
    bool ok = false;
    if (v.isDouble()) {
        const double d = v.toDouble(-1);
        ok = std::isfinite(d) && d >= 0 && d <= double(high) && std::floor(d) == d;
        if (ok)
            n = qint64(d);
    } else if (v.isString()) {
        const auto s = v.toString().trimmed();
        const qulonglong parsed =
            s.toULongLong(&ok, s.startsWith("0x", Qt::CaseInsensitive) ? 16 : 10);
        ok = ok && parsed <= qulonglong(high);
        if (ok)
            n = qint64(parsed);
    }
    if (!ok || n < 0 || n > high)
        throw Error("Invalid code patch " + key);
    return n;
}
const QRegularExpression symbol(QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$"));
const QRegularExpression sha256Pattern(QStringLiteral("^[a-fA-F0-9]{64}$"));

void checkC(const QString &source, const QJsonObject &headers) {
    // Bind every include to a file carried in the project. Do not allow computed
    // includes, alternative directive spellings or directives that open host paths.
    auto logical = source;
    logical.replace("\r\n", "\n").replace('\r', '\n').replace("\\\n", "");
    if (logical.contains("??") || logical.contains("%:") ||
        logical.contains(QRegularExpression("[\\x00-\\x08\\x0b-\\x0c\\x0e-\\x1f]")))
        throw Error("Unsupported preprocessor spelling in code patch");
    // Remove comments while respecting C string and character literal boundaries.
    // Preserve newlines so each real directive is validated independently.
    QString clean;
    QChar quote;
    bool block = false;
    for (qsizetype i = 0; i < logical.size(); ++i) {
        const QChar c = logical[i], next = i + 1 < logical.size() ? logical[i + 1] : QChar{};
        if (block) {
            if (c == '*' && next == '/') {
                block = false;
                ++i;
            } else if (c == '\n')
                clean += c;
        } else if (!quote.isNull()) {
            clean += c;
            if (c == '\\' && !next.isNull())
                clean += logical[++i];
            else if (c == quote)
                quote = {};
            else if (c == '\n')
                throw Error("Unterminated C literal in code patch");
        } else if (c == '/' && next == '*') {
            block = true;
            ++i;
            clean += ' ';
        } else if (c == '/' && next == '/') {
            while (i + 1 < logical.size() && logical[i + 1] != '\n')
                ++i;
        } else {
            clean += c;
            if (c == '"' || c == '\'')
                quote = c;
        }
    }
    if (block || !quote.isNull())
        throw Error("Unterminated C comment or literal in code patch");
    const QRegularExpression include(
        "^\\s*#\\s*include\\s*([<\"])([A-Za-z_][A-Za-z0-9_/.-]*)[>\"]\\s*$");
    const QRegularExpression directive(
        "^\\s*#\\s*(define|undef|if|ifdef|ifndef|else|elif|endif|error)\\b");
    for (auto line : clean.split('\n')) {
        line = line.trimmed();
        if (!line.startsWith('#'))
            continue;
        if (directive.match(line).hasMatch())
            continue;
        const auto match = include.match(line);
        if (!match.hasMatch() || !headers.contains(match.captured(2)))
            throw Error("Code patch requires a project header or an unsupported directive: " +
                        line);
    }
}

QString checkAssembly(const QString &source, bool allowSections = false) {
    // By default an in-place input is an instruction body. Expansion Pak assembly
    // modules may also switch between .text, .rodata, .data, and .bss sections.
    const QRegularExpression label("^(?:[A-Za-z_.$][\\w.$]*|\\d+)\\s*:\\s*");
    const QRegularExpression operation("^[a-zA-Z][a-zA-Z0-9.]*\\b");
    const QRegularExpression data(
        "^\\.(?:word|half|byte|float|double|space|balign|align|globl|global)\\s+");
    const QRegularExpression sectionDir(
        "^\\.(?:text|data|rodata|bss)$|^\\.section\\s+\\.(?:text|data|rodata|bss)\\b");
    auto logical = source;
    logical.replace("\r\n", "\n").replace('\r', '\n');
    if (logical.contains(QRegularExpression("[\\x00-\\x08\\x0b-\\x0c\\x0e-\\x1f]")))
        throw Error("Unsupported control character in assembly");
    QString clean;
    bool block = false, lineComment = false;
    int sourceLine = 1, blockLine = 0;
    for (qsizetype i = 0; i < logical.size(); ++i) {
        const auto c = logical[i];
        const auto next = i + 1 < logical.size() ? logical[i + 1] : QChar{};
        if (c == '\n') {
            clean += c;
            ++sourceLine;
            lineComment = false;
        } else if (lineComment) {
            clean += ' ';
        } else if (block) {
            clean += ' ';
            if (c == '*' && next == '/') {
                clean += ' ';
                ++i;
                block = false;
            }
        } else if (c == '#' || (c == '/' && next == '/')) {
            clean += ' ';
            lineComment = true;
        } else if (c == '/' && next == '*') {
            clean += "  ";
            ++i;
            block = true;
            blockLine = sourceLine;
        } else {
            clean += c;
        }
    }
    if (block)
        throw Error("Unterminated assembly block comment starting at source line " +
                    QString::number(blockLine));
    const QRegularExpression mode("^\\.set\\s+(?:noat|at|noreorder|reorder|nomacro|macro)$");
    sourceLine = 0;
    for (const auto &line : clean.split('\n')) {
        ++sourceLine;
        for (auto statement : line.split(';')) {
            statement = statement.trimmed();
            while (label.match(statement).hasMatch())
                statement = statement.mid(label.match(statement).capturedLength()).trimmed();
            if (statement.isEmpty())
                continue;
            if (mode.match(statement).hasMatch())
                continue;
            if (allowSections && sectionDir.match(statement).hasMatch())
                continue;
            if (statement.contains('\\') || statement.contains('"') ||
                !(operation.match(statement).hasMatch() || data.match(statement).hasMatch()))
                throw Error("Unsupported instruction-body statement at source line " +
                            QString::number(sourceLine) + ": " + statement +
                            ". Use instructions, labels, .word/.half/.byte/.float/.double/.space, "
                            ".align/.balign, .globl/.global or supported .set modes; "
                            "file and macro directives are not allowed.");
        }
    }
    return clean;
}
} // namespace

qint64 parsePatchInteger(const QJsonValue &v, qint64 fallback) {
    if (v.isDouble()) {
        const double d = v.toDouble(double(fallback));
        if (std::isfinite(d) && std::floor(d) == d &&
            d >= double(std::numeric_limits<qint64>::min()) &&
            d <= double(std::numeric_limits<qint64>::max()))
            return qint64(d);
        return fallback;
    }
    if (v.isString()) {
        bool ok = false;
        const auto s = v.toString().trimmed();
        if (s.startsWith('-')) {
            const qlonglong parsed = s.toLongLong(&ok, 10);
            return ok ? qint64(parsed) : fallback;
        }
        const qulonglong parsed =
            s.toULongLong(&ok, s.startsWith("0x", Qt::CaseInsensitive) ? 16 : 10);
        if (ok && parsed <= qulonglong(std::numeric_limits<qint64>::max()))
            return qint64(parsed);
    }
    return fallback;
}

bool isExpansionPakPatch(const QJsonObject &patch) {
    return patch.value("allocation").toString() == "expansionPak";
}

bool hasEnabledExpansionPakPatches(const QJsonArray &patches) {
    for (const auto &v : patches) {
        const auto p = v.toObject();
        if (p["enabled"].toBool(true) && isExpansionPakPatch(p))
            return true;
    }
    return false;
}

void validateModuleSource(const QString &source, const QMap<QString, QByteArray> &headers) {
    QJsonObject names;
    for (auto it = headers.cbegin(); it != headers.cend(); ++it)
        names[it.key()] = true;
    checkC(source, names);
}

void validateUserPatches(const QJsonValue &value) {
    if (!value.isArray())
        throw Error("codePatches must be an array");
    static const QSet<QString> allowedPatchKeys{
        "id",          "language",          "source",        "sourceFile",
        "owner",       "module",            "allocation",    "entry",
        "offset",      "address",           "size",          "expectedSha256",
        "autoExpectedSha256", "expectedSourceSha256", "bindings", "headers",
        "after",       "inlineConstants",   "padWithNop",    "dataParts",
        "enabled"};
    QSet<QString> ids;
    for (const auto &v : value.toArray()) {
        if (!v.isObject())
            throw Error("Each code patch must be a JSON object");
        const auto p = v.toObject();
        for (const auto &k : p.keys()) {
            if (!allowedPatchKeys.contains(k))
                throw Error("Unknown code patch field: " + k);
        }
        const auto id = p["id"].toString();
        const auto lang = p["language"].toString();
        if (!symbol.match(id).hasMatch() || id.size() > 96)
            throw Error("Patch id must be a C identifier of up to 96 characters, such as my_patch. "
                        "Use letters, digits and underscores, starting with a letter or underscore.");
        if (ids.contains(id))
            throw Error("Duplicate code patch id: " + id);
        ids.insert(id);
        if ((lang != "c" && lang != "asm") || !p["source"].isString() ||
            p["source"].toString().trimmed().isEmpty())
            throw Error("Code patch " + id + " needs C or assembly source");
        if (p.contains("enabled") && !p["enabled"].isBool())
            throw Error("Invalid code patch enabled flag");
        if (p.contains("padWithNop") && !p["padWithNop"].isBool())
            throw Error("Invalid code patch padWithNop flag");
        if (p.contains("allocation")) {
            const auto alloc = p["allocation"].toString();
            if (alloc != "fixed" && alloc != "expansionPak")
                throw Error("Unknown code patch allocation: " + alloc +
                            " (expected fixed or expansionPak)");
        }
        if (p.contains("module")) {
            if (isExpansionPakPatch(p))
                throw Error("Choose module or allocation:\"expansionPak\", not both");
            if (lang != "c" || !symbol.match(p["module"].toString()).hasMatch() ||
                !sha256Pattern.match(p["expectedSourceSha256"].toString()).hasMatch())
                throw Error(
                    "A build module needs C source, its build name and the original source digest");
            continue;
        }
        if (p.contains("bindings") && !p["bindings"].isObject())
            throw Error("Invalid code patch bindings");
        const auto bindings = p["bindings"].toObject();
        for (const auto &key : bindings.keys()) {
            if (!symbol.match(key).hasMatch())
                throw Error("Invalid code patch symbol " + key);
            number(bindings, key, 0xffffffff);
        }
        if (p.contains("headers") && !p["headers"].isObject())
            throw Error("Invalid code patch headers");
        const auto headers = p["headers"].toObject();
        for (const auto &key : headers.keys()) {
            if (!QRegularExpression("^[A-Za-z_][A-Za-z0-9_/-]*\\.h$").match(key).hasMatch() ||
                !headers[key].isString())
                throw Error("Invalid code patch header " + key);
            checkC(headers[key].toString(), headers);
        }
        if (isExpansionPakPatch(p)) {
            for (const char *forbidden : {"offset", "address", "size", "expectedSha256", "after", "dataParts"})
                if (p.contains(QLatin1String(forbidden)))
                    throw Error(QString("Expansion Pak patch %1 must not specify %2; the editor manages its 0x80500000+ RAM and ROM tail placement")
                                    .arg(id, QString::fromLatin1(forbidden)));
            if (p.contains("entry") && !p["entry"].toString().isEmpty() &&
                !symbol.match(p["entry"].toString()).hasMatch())
                throw Error("Invalid Expansion Pak entry symbol");
            if (lang == "c")
                checkC(p["source"].toString(), headers);
            else
                checkAssembly(p["source"].toString(), true);
            continue;
        }
        const auto start = number(p, "offset", 0x7fffffff);
        const auto address = number(p, "address", 0xffffffff);
        const auto size = number(p, "size", 0x800000);
        if (start < 0x40 || (start | address | size) % 4 || size < 4 || address < 0x80000000 ||
            address + size > 0x80800000)
            throw Error("Code patch requires an aligned ROM allocation and game RAM address");
        if (!sha256Pattern.match(p["expectedSha256"].toString()).hasMatch())
            throw Error("Code patch needs the expected digest of its original allocation");
        if (p.contains("dataParts")) {
            if (lang != "c" || !p["dataParts"].isArray())
                throw Error("dataParts is supported only as an array on C code patches");
            QSet<QString> seenSections;
            for (const auto &dv : p["dataParts"].toArray()) {
                if (!dv.isObject())
                    throw Error("Each dataPart must be an object");
                const auto dp = dv.toObject();
                const auto sec = dp["section"].toString();
                if ((sec != ".rodata" && sec != ".data") || seenSections.contains(sec))
                    throw Error("Invalid or duplicate dataPart section: " + sec);
                seenSections.insert(sec);
                const auto dStart = number(dp, "offset", 0x7fffffff);
                const auto dAddr = number(dp, "address", 0xffffffff);
                const auto dSize = number(dp, "size", 0x800000);
                if (dStart < 0x40 || (dStart | dAddr | dSize) % 4 || dSize < 4 ||
                    dAddr < 0x80000000 || dAddr + dSize > 0x80800000 ||
                    !sha256Pattern.match(dp["expectedSha256"].toString()).hasMatch())
                    throw Error("Invalid dataPart allocation or expectedSha256 on " + id);
            }
        }
        if (lang == "c") {
            if (!symbol.match(p["entry"].toString()).hasMatch())
                throw Error("C patch needs an entry function");
            checkC(p["source"].toString(), headers);
        } else
            checkAssembly(p["source"].toString());
    }
}

UserExtensionBuild buildUserExpansionPak(const QJsonArray &patches, const Compiler &compiler,
                                         const QString &directory) {
    validateUserPatches(patches);
    UserExtensionBuild out;
    struct PendingMod {
        QJsonObject patch;
        CompiledModule compiled;
    };
    QVector<PendingMod> built;
    quint32 currentAddress = UserExtensionPlacement::ramBase;
    for (const auto &v : patches) {
        const auto p = v.toObject();
        if (!p["enabled"].toBool(true) || !isExpansionPakPatch(p))
            continue;
        if (!built.isEmpty() && built.last().compiled.bssBytes > 0) {
            // Materialize any intermediate module's .bss as zero-initialized bytes in the
            // contiguous DMA payload so only the final module's .bss needs separate zeroing.
            const quint32 pad = built.last().compiled.bssBytes;
            built.last().compiled.bytes.append(QByteArray(qsizetype(pad), 0));
            built.last().compiled.bssBytes = 0;
        }
        const auto mod = compileUserPatch(p, compiler, directory, out.exportedSymbols, currentAddress);
        for (auto it = mod.symbols.cbegin(); it != mod.symbols.cend(); ++it) {
            if (out.exportedSymbols.contains(it.key()))
                throw Error("Duplicate public symbol across Expansion Pak modules: " + it.key());
            out.exportedSymbols.insert(it.key(), it.value());
        }
        currentAddress += quint32(mod.bytes.size()) + mod.bssBytes;
        if (currentAddress > UserExtensionPlacement::ramEnd)
            throw Error("User Expansion Pak modules exceed 0x80500000..0x807dffff");
        built.append({p, mod});
    }
    for (const auto &item : built) {
        out.payload += item.compiled.bytes;
        out.bssBytes = item.compiled.bssBytes;
        ++out.moduleCount;
        out.modules.append(UserExtensionModuleInfo{item.patch["id"].toString(),
                                                   item.patch["language"].toString(),
                                                   item.compiled.address,
                                                   quint32(item.compiled.bytes.size()),
                                                   item.compiled.bssBytes,
                                                   item.compiled.entries,
                                                   item.compiled.symbols});
    }
    return out;
}

CompiledModule compileUserPatch(const QJsonObject &p, const Compiler &compiler,
                                const QString &directory,
                                const QMap<QString, quint32> &extraBindings,
                                quint32 expansionAddress) {
    validateUserPatches(QJsonArray{p});
    if (p.contains("module"))
        throw Error("Build-module patches need the active export build context; use build-plan");
    const auto id = p["id"].toString();
    QMap<QString, quint32> symbols = extraBindings;
    const auto bindings = p["bindings"].toObject();
    for (const auto &key : bindings.keys())
        symbols[key] = quint32(number(bindings, key, 0xffffffff));
    QMap<QString, QByteArray> includes;
    const auto headers = p["headers"].toObject();
    for (const auto &key : headers.keys())
        includes[key] = headers[key].toString().toUtf8();
    const auto dir = QDir(directory).filePath("user-patches/" + id);

    if (isExpansionPakPatch(p)) {
        const bool isAsm = p["language"].toString() == "asm";
        const QByteArray src = isAsm ? checkAssembly(p["source"].toString(), true).toUtf8()
                                     : p["source"].toString().toUtf8();
        return compiler.compileExpansionModule(src, dir, "lc_user_" + id, expansionAddress, isAsm,
                                               includes, symbols);
    }

    const auto address = quint32(number(p, "address", 0xffffffff));
    if (p["language"] == "c") {
        if (p.contains("dataParts") && !p["dataParts"].toArray().isEmpty()) {
            QMap<QString, quint32> dataAddrs;
            for (const auto &dv : p["dataParts"].toArray()) {
                const auto dp = dv.toObject();
                dataAddrs.insert(dp["section"].toString(),
                                 quint32(number(dp, "address", 0xffffffff)));
            }
            return compiler.compileMultiPartModule(p["source"].toString().toUtf8(), dir,
                                                   "lc_user_" + id, address, dataAddrs, includes,
                                                   symbols);
        }
        return compiler.compileModule(p["source"].toString().toUtf8(), dir, "lc_user_" + id,
                                      address, includes, symbols,
                                      p["inlineConstants"].toBool(false));
    }
    CompiledModule module;
    module.address = address;
    module.bytes = compiler.assembleOwner(checkAssembly(p["source"].toString()).toUtf8(), dir,
                                          "lc_user_" + id, address, symbols, true);
    module.functionExtent = quint32(module.bytes.size());
    return module;
}

QByteArray fitUserPatch(const QJsonObject &p, const CompiledModule &module) {
    if (isExpansionPakPatch(p)) {
        if (quint64(module.bytes.size()) + module.bssBytes > UserExtensionPlacement::ramCapacity)
            throw Error("Expansion Pak patch " + p["id"].toString() +
                        " exceeds User Expansion Pak capacity");
        return module.bytes;
    }
    const auto size = number(p, "size", 0x800000);
    const auto id = p["id"].toString();
    if (p["language"] == "c" &&
        (!module.entries.contains(p["entry"].toString()) ||
         module.entries.value(p["entry"].toString()) != quint32(number(p, "address", 0xffffffff))))
        throw Error("Code patch entry must start at the declared RAM address: " + id);
    auto bytes = p["language"] == "c" && module.bytes.size() > size ? module.fitOwner(size)
                                                                    : module.bytes;
    if (bytes.isEmpty() || bytes.size() > size || (bytes.size() % 4))
        throw Error("Code patch " + id + " does not fit its ROM allocation (" +
                    QString::number(bytes.size()) + " compiled bytes, " +
                    QString::number(size) + " available bytes)");
    if (p["padWithNop"].toBool(false) && bytes.size() < size)
        bytes.append(QByteArray(qsizetype(size) - bytes.size(), 0));
    return bytes;
}

QMap<QString, QByteArray> fitUserPatchDataParts(const QJsonObject &p,
                                                const CompiledModule &module) {
    QMap<QString, QByteArray> out;
    if (!p.contains("dataParts"))
        return out;
    const auto id = p["id"].toString();
    for (const auto &dv : p["dataParts"].toArray()) {
        const auto dp = dv.toObject();
        const auto sec = dp["section"].toString();
        const auto cap = qsizetype(number(dp, "size", 0x800000));
        auto raw = module.dataSections.value(sec);
        if (raw.size() > cap) {
            // The assembler rounds read-only sections up to 16 bytes; trim trailing padding zeros.
            const qsizetype extra = raw.size() - cap;
            if (extra < 16 && raw.sliced(cap) == QByteArray(extra, 0))
                raw.truncate(cap);
        }
        if (raw.size() > cap)
            throw Error(QString("Code patch %1 section %2 exceeds its allocation (%3 compiled bytes, "
                                "%4 available bytes)")
                            .arg(id, sec)
                            .arg(raw.size())
                            .arg(cap));
        if (raw.size() < cap)
            raw.append(QByteArray(cap - raw.size(), 0));
        out.insert(sec, raw);
    }
    return out;
}

void addUserPatches(ExportPlan &plan, const QJsonArray &patches, const Compiler &compiler,
                    const QString &directory, QStringList &report) {
    validateUserPatches(patches);
    const auto extBuild = buildUserExpansionPak(patches, compiler, directory);
    const QMap<QString, quint32> extSymbols = extBuild.exportedSymbols;

    if (extBuild.moduleCount > 0) {
        plan.add(
            "user-extension", {"scene-logic"},
            [extBuild, &report](QByteArray &image) {
                const auto existingDesc = image.mid(UserExtensionPlacement::descriptorOffset,
                                                    UserExtensionPlacement::descriptorSize);
                if (existingDesc != QByteArray(UserExtensionPlacement::descriptorSize, char(-1)))
                    throw Error("Another export owner occupies the User Expansion Pak descriptor "
                                "slot at z64 0x27c5b00");
                const qsizetype alignedOffset =
                    (std::max<qsizetype>(0x2800000, image.size()) + 15) & ~qsizetype(15);
                if (quint64(alignedOffset) + extBuild.payload.size() > 0x4000000ULL)
                    throw Error("User Expansion Pak payload exceeds the 64 MB cartridge space");
                if (image.size() < alignedOffset)
                    image.append(QByteArray(alignedOffset - image.size(), char(-1)));
                UserExtensionPlacement placement;
                placement.romOffset = quint32(alignedOffset);
                placement.ramAddress = UserExtensionPlacement::ramBase;
                placement.loadBytes = quint32(extBuild.payload.size());
                placement.bssBytes = extBuild.bssBytes;
                placement.moduleCount = extBuild.moduleCount;
                placement.payload = extBuild.payload;
                image.append(extBuild.payload);
                image.replace(UserExtensionPlacement::descriptorOffset,
                              UserExtensionPlacement::descriptorSize, placement.descriptor());
                report << QString("Compiled %1 User Expansion Pak module(s) at RAM 0x80500000..0x%2 "
                                  "(%3 loaded bytes, %4 .bss bytes, ROM 0x%5); requires an 8 MiB "
                                  "Expansion Pak")
                              .arg(extBuild.moduleCount)
                              .arg(placement.ramAddress + placement.totalRamBytes(), 0, 16)
                              .arg(placement.loadBytes)
                              .arg(placement.bssBytes)
                              .arg(placement.romOffset, 0, 16);
            },
            {{UserExtensionPlacement::descriptorOffset,
              UserExtensionPlacement::descriptorOffset + UserExtensionPlacement::descriptorSize}});
    }

    QVector<ExportRange> used;
    for (const auto &value : patches) {
        const auto p = value.toObject();
        if (!p["enabled"].toBool(true) || p.contains("module") || isExpansionPakPatch(p))
            continue;
        const auto start = number(p, "offset", 0x7fffffff), size = number(p, "size", 0x800000);
        const auto address = quint32(number(p, "address", 0xffffffff));
        const auto id = p["id"].toString();
        ExportPlan::Ranges patchRanges{{start, start + size}};
        for (const auto &dv : p["dataParts"].toArray()) {
            const auto dp = dv.toObject();
            const auto dStart = number(dp, "offset", 0x7fffffff);
            const auto dSize = number(dp, "size", 0x800000);
            patchRanges.append({dStart, dStart + dSize});
        }
        for (const auto &r : patchRanges) {
            for (const auto &other : used)
                if (r.begin < other.end && other.begin < r.end)
                    throw Error("Code patch " + id + " overlaps another enabled code patch");
            used.append(r);
        }
        QStringList dependencies{"scene-logic"};
        if (extBuild.moduleCount > 0)
            dependencies.append("user-extension");
        const auto after = p["after"].toString();
        if (!after.isEmpty() && !dependencies.contains(after))
            dependencies.append(after);
        const auto step = "user-" + id;
        plan.add(
            step, dependencies,
            [=, &compiler, &report](QByteArray &image) {
                if (start + size > image.size() ||
                    sha256(image.mid(start, size)) !=
                        p["expectedSha256"].toString().toLatin1().toLower())
                    throw Error("Code patch " + id +
                                " conflicts with the current ROM bytes at z64 0x" +
                                QString::number(start, 16));
                for (const auto &dv : p["dataParts"].toArray()) {
                    const auto dp = dv.toObject();
                    const auto dStart = number(dp, "offset", 0x7fffffff);
                    const auto dSize = number(dp, "size", 0x800000);
                    if (dStart + dSize > image.size() ||
                        sha256(image.mid(dStart, dSize)) !=
                            dp["expectedSha256"].toString().toLatin1().toLower())
                        throw Error("Code patch " + id + " " + dp["section"].toString() +
                                    " conflicts with the current ROM bytes at z64 0x" +
                                    QString::number(dStart, 16));
                }
                const auto compiled = compileUserPatch(p, compiler, directory, extSymbols);
                const auto bytes = fitUserPatch(p, compiled);
                const auto dataFitted = fitUserPatchDataParts(p, compiled);
                image.replace(start, bytes.size(), bytes);
                for (const auto &dv : p["dataParts"].toArray()) {
                    const auto dp = dv.toObject();
                    const auto sec = dp["section"].toString();
                    const auto dStart = number(dp, "offset", 0x7fffffff);
                    const auto secBytes = dataFitted.value(sec);
                    image.replace(dStart, secBytes.size(), secBytes);
                }
                report << QString("Compiled %1 patch %2 at z64 0x%3, RAM 0x%4 (%5 bytes)")
                              .arg(p["language"].toString(), id)
                              .arg(start, 0, 16)
                              .arg(address, 0, 16)
                              .arg(bytes.size());
            },
            patchRanges);
        if (!after.isEmpty())
            plan.compose(step, after, patchRanges);
    }
}
} // namespace lordly
