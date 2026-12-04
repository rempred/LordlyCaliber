#include "rebuild/user_patches.h"
#include <QDir>
#include <QJsonArray>
#include <QRegularExpression>
#include <QSet>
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
QString checkAssembly(const QString &source) {
    // This input is an in-place instruction body. A new section would be discarded
    // by assembleOwner; includes and macros could escape the project workspace.
    const QRegularExpression label("^(?:[A-Za-z_.$][\\w.$]*|\\d+)\\s*:\\s*");
    const QRegularExpression operation("^[a-zA-Z][a-zA-Z0-9.]*\\b");
    const QRegularExpression data(
        "^\\.(?:word|half|byte|float|double|balign|align|globl|global)\\s+");
    auto logical = source;
    logical.replace("\r\n", "\n").replace('\r', '\n');
    if (logical.contains(QRegularExpression("[\\x00-\\x08\\x0b-\\x0c\\x0e-\\x1f]")))
        throw Error("Unsupported control character in assembly");
    // Accept the comment conventions used by shipped assembly. Compile exactly
    // this normalized text as well, so validation and assembler interpretation
    // cannot disagree about whether a directive is inside a comment.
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
            if (statement.contains('\\') || statement.contains('"') ||
                !(operation.match(statement).hasMatch() || data.match(statement).hasMatch()))
                throw Error("Unsupported instruction-body statement at source line " +
                            QString::number(sourceLine) + ": " + statement +
                            ". Use instructions, labels, .word/.half/.byte/.float/.double, "
                            ".align/.balign, .globl/.global or supported .set modes; "
                            "file, section and macro directives are not allowed.");
        }
    }
    return clean;
}
} // namespace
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
        "id", "language", "source", "sourceFile", "owner", "module", "entry", "offset",
        "address", "size", "expectedSha256", "expectedSourceSha256", "bindings", "headers",
        "after", "inlineConstants", "enabled"};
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
        if (p.contains("module")) {
            if (lang != "c" || !symbol.match(p["module"].toString()).hasMatch() ||
                !QRegularExpression("^[A-Fa-f0-9]{64}$")
                     .match(p["expectedSourceSha256"].toString())
                     .hasMatch())
                throw Error(
                    "A build module needs C source, its build name and the original source digest");
            continue;
        }
        const auto start = number(p, "offset", 0x7fffffff);
        const auto address = number(p, "address", 0xffffffff);
        const auto size = number(p, "size", 0x800000);
        if (start < 0x40 || (start | address | size) % 4 || size < 4 || address < 0x80000000 ||
            address + size > 0x80800000)
            throw Error("Code patch requires an aligned ROM allocation and game RAM address");
        if (!QRegularExpression("^[a-fA-F0-9]{64}$")
                 .match(p["expectedSha256"].toString())
                 .hasMatch())
            throw Error("Code patch needs the expected digest of its original allocation");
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
        if (lang == "c") {
            if (!symbol.match(p["entry"].toString()).hasMatch())
                throw Error("C patch needs an entry function");
            checkC(p["source"].toString(), headers);
        } else
            checkAssembly(p["source"].toString());
    }
}
CompiledModule compileUserPatch(const QJsonObject &p, const Compiler &compiler,
                                const QString &directory) {
    validateUserPatches(QJsonArray{p});
    if (p.contains("module"))
        throw Error("Build-module patches need the active export build context; use build-plan");
    const auto id = p["id"].toString();
    const auto address = quint32(number(p, "address", 0xffffffff));
    QMap<QString, quint32> symbols;
    const auto bindings = p["bindings"].toObject();
    for (const auto &key : bindings.keys())
        symbols[key] = quint32(number(bindings, key, 0xffffffff));
    const auto dir = QDir(directory).filePath("user-patches/" + id);
    if (p["language"] == "c") {
        QMap<QString, QByteArray> includes;
        const auto headers = p["headers"].toObject();
        for (const auto &key : headers.keys())
            includes[key] = headers[key].toString().toUtf8();
        const auto module = compiler.compileModule(p["source"].toString().toUtf8(), dir,
                                                   "lc_user_" + id, address, includes, symbols,
                                                   p["inlineConstants"].toBool(false));
        // Entry placement is checked by fitUserPatch, so inspection can show the
        // candidate instructions even if the declared entry was placed elsewhere.
        return module;
    }
    CompiledModule module;
    module.address = address;
    module.bytes = compiler.assembleOwner(checkAssembly(p["source"].toString()).toUtf8(), dir,
                                          "lc_user_" + id, address, symbols, true);
    module.functionExtent = quint32(module.bytes.size());
    return module;
}
QByteArray fitUserPatch(const QJsonObject &p, const CompiledModule &module) {
    const auto size = number(p, "size", 0x800000);
    const auto id = p["id"].toString();
    if (p["language"] == "c" &&
        (!module.entries.contains(p["entry"].toString()) ||
         module.entries.value(p["entry"].toString()) != quint32(number(p, "address", 0xffffffff))))
        throw Error("Code patch entry must start at the declared RAM address: " + id);
    const auto bytes = p["language"] == "c" && module.bytes.size() > size
                           ? module.fitOwner(size) : module.bytes;
    if (bytes.isEmpty() || bytes.size() > size || (bytes.size() % 4))
        throw Error("Code patch " + id + " does not fit its ROM allocation (" +
                    QString::number(bytes.size()) + " compiled bytes, " +
                    QString::number(size) + " available bytes)");
    return bytes;
}
void addUserPatches(ExportPlan &plan, const QJsonArray &patches, const Compiler &compiler,
                    const QString &directory, QStringList &report) {
    validateUserPatches(patches);
    QVector<ExportRange> used;
    for (const auto &value : patches) {
        const auto p = value.toObject();
        if (!p["enabled"].toBool(true) || p.contains("module"))
            continue;
        const auto start = number(p, "offset", 0x7fffffff), size = number(p, "size", 0x800000);
        const auto address = quint32(number(p, "address", 0xffffffff));
        const ExportRange range{start, start + size};
        const auto id = p["id"].toString();
        for (const auto &other : used)
            if (range.begin < other.end && other.begin < range.end)
                throw Error("Code patch " + id + " overlaps another enabled code patch");
        used.append(range);
        QStringList dependencies{"scene-logic"};
        const auto after = p["after"].toString();
        if (!after.isEmpty() && !dependencies.contains(after))
            dependencies.append(after);
        const auto step = "user-" + id;
        plan.add(step, dependencies,
                 [=, &compiler, &report](QByteArray &image) {
                     if (start + size > image.size() ||
                         sha256(image.mid(start, size)) !=
                             p["expectedSha256"].toString().toLatin1().toLower())
                         throw Error("Code patch " + id +
                                     " conflicts with the current ROM bytes at z64 0x" +
                                     QString::number(start, 16));
                     const auto bytes = fitUserPatch(p, compileUserPatch(p, compiler, directory));
                     image.replace(start, bytes.size(), bytes);
                     report << QString("Compiled %1 patch %2 at z64 0x%3, RAM 0x%4 (%5 bytes)")
                                   .arg(p["language"].toString(), id)
                                   .arg(start, 0, 16)
                                   .arg(address, 0, 16)
                                   .arg(bytes.size());
                 },
                 {range});
        if (!after.isEmpty())
            plan.compose(step, after, ExportPlan::Ranges{range});
    }
}
} // namespace lordly
