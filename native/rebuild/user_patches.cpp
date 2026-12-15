#include "rebuild/user_patches.h"
#include "rebuild/tu_patch_compiler.h"
#include "engine/archive.h"
#include "engine/resource.h"
#include "engine/user_extension.h"
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#include <bit>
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

static bool isPackagedAcceptedHeader(const QString &name) {
    if (name.contains("..") || name.startsWith('/') || name.contains('\\'))
        return false;
    static const QRegularExpression valid("^[A-Za-z_][A-Za-z0-9_/-]*\\.h$");
    return valid.match(name).hasMatch() &&
           QFile::exists(":/game/accepted/library/" + (name.startsWith("include/") ? name : "include/" + name));
}

static QByteArray readPackagedAcceptedHeader(const QString &name) {
    QFile file(":/game/accepted/library/" + (name.startsWith("include/") ? name : "include/" + name));
    if (!file.open(QIODevice::ReadOnly))
        throw Error("Missing packaged accepted library header: " + name);
    return file.readAll();
}

static void collectPackagedAcceptedIncludes(const QString &source,
                                            QMap<QString, QByteArray> &includes) {
    static const QRegularExpression includeRe(
        "^\\s*#\\s*include\\s*[<\"]([A-Za-z_][A-Za-z0-9_/.-]*)[>\"]\\s*$");
    QStringList queue;
    auto scan = [&](const QString &text) {
        QString normalized = text;
        normalized.replace("\r\n", "\n").replace('\r', '\n');
        for (const auto &rawLine : normalized.split('\n')) {
            const auto match = includeRe.match(rawLine.trimmed());
            if (!match.hasMatch())
                continue;
            const QString name = match.captured(1);
            if (!includes.contains(name) && isPackagedAcceptedHeader(name)) {
                includes.insert(name, readPackagedAcceptedHeader(name));
                queue.append(name);
            }
        }
    };
    scan(source);
    const auto existingKeys = includes.keys();
    for (const auto &key : existingKeys)
        scan(QString::fromUtf8(includes.value(key)));
    for (int i = 0; i < queue.size(); ++i)
        scan(QString::fromUtf8(includes.value(queue[i])));
}

void checkC(const QString &source, const QJsonObject &headers, bool body = false) {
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
            clean += body ? QChar(' ') : c;
            if (c == '\\' && !next.isNull()) {
                ++i;
                if (!body) clean += logical[i];
            } else if (c == quote)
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
    if (body) {
        const auto blockText = clean.trimmed();
        int depth = 0;
        if (!source.trimmed().startsWith('{') || !source.trimmed().endsWith('}') ||
            !blockText.startsWith('{') || !blockText.endsWith('}') || blockText.contains('#') ||
            blockText.contains("<%") || blockText.contains("%>"))
            throw Error("A shiftable owner requires one C body enclosed in braces");
        for (qsizetype i = 0; i < blockText.size(); ++i) {
            if (blockText[i] == '{') ++depth;
            if (blockText[i] == '}') --depth;
            if (!depth && i + 1 < blockText.size())
                throw Error("Only the authenticated function body can be replaced");
        }
        if (depth) throw Error("Unbalanced shiftable function body");
        return;
    }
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
        if (!match.hasMatch() ||
            (!headers.contains(match.captured(2)) && !isPackagedAcceptedHeader(match.captured(2))))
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

bool isDataPatch(const QJsonObject &patch) {
    const QString lang = patch.value("language").toString();
    return lang == "hex" || lang == "data";
}

bool isRomTailPatch(const QJsonObject &patch) {
    return patch.value("allocation").toString() == "romTail";
}

bool hasEnabledExpansionPakPatches(const QJsonArray &patches) {
    for (const auto &v : patches) {
        const auto p = v.toObject();
        if (p["enabled"].toBool(true) && isExpansionPakPatch(p))
            return true;
    }
    return false;
}

QByteArray parsePatchHexBytes(const QString &source) {
    QString logical = source;
    logical.replace("\r\n", "\n").replace('\r', '\n');
    QString clean;
    bool block = false, lineComment = false;
    for (qsizetype i = 0; i < logical.size(); ++i) {
        const QChar c = logical[i];
        const QChar next = i + 1 < logical.size() ? logical[i + 1] : QChar{};
        if (c == '\n') {
            lineComment = false;
        } else if (lineComment) {
            continue;
        } else if (block) {
            if (c == '*' && next == '/') {
                block = false;
                ++i;
            }
        } else if (c == '#' || (c == '/' && next == '/')) {
            lineComment = true;
        } else if (c == '/' && next == '*') {
            block = true;
            ++i;
        } else {
            clean += c;
        }
    }
    if (block)
        throw Error("Unterminated block comment in hex patch source");
    clean.replace(QRegularExpression("0[xX]"), "");
    QByteArray hexDigits;
    for (const QChar c : clean) {
        if (c.isSpace() || c == ',' || c == '_' || c == ':')
            continue;
        const ushort u = c.unicode();
        const bool isHex = (u >= '0' && u <= '9') || (u >= 'a' && u <= 'f') || (u >= 'A' && u <= 'F');
        if (!isHex)
            throw Error(QString("Invalid character '%1' in hex patch source").arg(c));
        hexDigits.append(char(u));
    }
    if (hexDigits.isEmpty() || (hexDigits.size() % 2) != 0)
        throw Error("Hex patch source must contain a nonempty even number of hex digits");
    return QByteArray::fromHex(hexDigits);
}

namespace {
void writeTypedField(QByteArray &buf, qsizetype pos, const QJsonObject &f) {
    const QString type = f["type"].toString("u8").trimmed().toLower();
    const QJsonValue val = f["value"];
    auto ensureLen = [&](qsizetype len) {
        if (pos < 0 || pos + len > buf.size())
            throw Error(QString("Data patch field at offset %1 (%2 bytes) exceeds buffer (%3 bytes)")
                            .arg(pos).arg(len).arg(buf.size()));
    };
    if (type == "hex") {
        const auto raw = parsePatchHexBytes(val.toString());
        ensureLen(raw.size());
        buf.replace(pos, raw.size(), raw);
        return;
    }
    if (type == "f32" || type == "float") {
        if (!val.isDouble() || !std::isfinite(val.toDouble()))
            throw Error("Data patch f32 field requires a finite number");
        ensureLen(4);
        put32(buf, pos, std::bit_cast<quint32>(float(val.toDouble())));
        return;
    }
    const qint64 n = parsePatchInteger(val, std::numeric_limits<qint64>::min());
    if (n == std::numeric_limits<qint64>::min())
        throw Error("Invalid integer value in data patch field");
    if (type == "u8") {
        if (n < 0 || n > 255) throw Error("u8 field value out of range (0..255)");
        ensureLen(1);
        put8(buf, pos, quint8(n));
    } else if (type == "s8") {
        if (n < -128 || n > 127) throw Error("s8 field value out of range (-128..127)");
        ensureLen(1);
        put8(buf, pos, quint8(qint8(n)));
    } else if (type == "u16") {
        if (n < 0 || n > 65535) throw Error("u16 field value out of range (0..65535)");
        ensureLen(2);
        put16(buf, pos, quint16(n));
    } else if (type == "s16") {
        if (n < -32768 || n > 32767) throw Error("s16 field value out of range (-32768..32767)");
        ensureLen(2);
        put16(buf, pos, quint16(qint16(n)));
    } else if (type == "u32" || type == "ptr") {
        if (n < 0 || n > 0xffffffffLL) throw Error("u32 field value out of range");
        ensureLen(4);
        put32(buf, pos, quint32(n));
    } else if (type == "s32") {
        if (n < -2147483648LL || n > 2147483647LL) throw Error("s32 field value out of range");
        ensureLen(4);
        put32(buf, pos, quint32(qint32(n)));
    } else {
        throw Error("Unsupported data patch field type: " + type +
                    " (expected u8, s8, u16, s16, u32, s32, f32, ptr, or hex)");
    }
}

QByteArray buildLevel0Lh5(const QString &memberName, const QByteArray &decoded) {
    const QByteArray nameBytes = (memberName.isEmpty() ? QStringLiteral("data.bin") : memberName).toLatin1().left(64);
    const QByteArray packed = encodeLh5(decoded);
    if (packed.size() > 0x1000000 || decodeLh5(packed, decoded.size()) != decoded)
        throw Error("LH5 compression failed readback");
    const int baseSize = 22 + nameBytes.size() + 2; // +2 for CRC16
    QByteArray header(baseSize, 0);
    put8(header, 0, quint8(baseSize - 2));
    header.replace(2, 5, "-lh5-");
    auto putLe32Local = [&](int at, quint32 v) {
        header[at] = char(v & 0xff);
        header[at + 1] = char((v >> 8) & 0xff);
        header[at + 2] = char((v >> 16) & 0xff);
        header[at + 3] = char((v >> 24) & 0xff);
    };
    auto putLe16Local = [&](int at, quint16 v) {
        header[at] = char(v & 0xff);
        header[at + 1] = char((v >> 8) & 0xff);
    };
    putLe32Local(7, quint32(packed.size()));
    putLe32Local(11, quint32(decoded.size()));
    put8(header, 19, 0x20);
    put8(header, 20, 0);
    put8(header, 21, quint8(nameBytes.size()));
    header.replace(22, nameBytes.size(), nameBytes);
    putLe16Local(22 + nameBytes.size(), lhaCrc16(decoded));
    quint8 sum = 0;
    for (int at = 2; at < baseSize; ++at)
        sum += quint8(header[at]);
    put8(header, 1, sum);
    return header + packed;
}
} // namespace

QByteArray materializeDataPatchBytes(const QJsonObject &p, const Rom &rom) {
    const QString id = p["id"].toString();
    const QString container = p["container"].toString().trimmed().toLower();
    const bool tail = isRomTailPatch(p);
    const qint64 off = p.contains("offset") ? number(p, "offset", 0x7fffffff) : -1;
    const qint64 sz = p.contains("size") ? number(p, "size", 0x2000000) : -1;
    const bool hasSource = p.contains("source") && !p["source"].toString().trimmed().isEmpty();

    QByteArray basePayload;
    if (!hasSource) {
        if (container == "lha" && off >= 0) {
            basePayload = LhaMember::read(rom.bytes(), qsizetype(off)).decode(rom);
        } else if (container == "lzss" && off >= 0) {
            const qint64 alloc = sz > 0 ? sz : (4 + qint64(u32(rom.bytes(), qsizetype(off))));
            basePayload = Resource::load(rom, qsizetype(off), qsizetype(alloc)).decoded;
        } else if (!tail && off >= 0 && sz > 0 && off + sz <= rom.bytes().size() &&
                   (p.contains("rows") || p.contains("bytePatches"))) {
            basePayload = rom.bytes().mid(qsizetype(off), qsizetype(sz));
        }
    }

    QByteArray out = hasSource ? parsePatchHexBytes(p["source"].toString()) : basePayload;
    if (p.contains("stride") || p.contains("rows")) {
        const qsizetype stride = qsizetype(number(p, "stride", 65536));
        if (stride < 1)
            throw Error("Data patch stride must be >= 1");
        if (out.isEmpty() && p.contains("count")) {
            const qsizetype count = qsizetype(number(p, "count", 65536));
            out = QByteArray(count * stride, 0);
        }
        for (const auto &rv : p["rows"].toArray()) {
            const auto rObj = rv.toObject();
            const qsizetype rowIdx = qsizetype(number(rObj, "row", 65535));
            if (out.size() < (rowIdx + 1) * stride) {
                if (!basePayload.isEmpty())
                    throw Error(QString("Data patch %1 row %2 exceeds existing table (%3 bytes)")
                                    .arg(id).arg(rowIdx).arg(out.size()));
                out.resize((rowIdx + 1) * stride, char(0));
            }
            const qsizetype rowStart = rowIdx * stride;
            if (rObj.contains("hex")) {
                const auto rh = parsePatchHexBytes(rObj["hex"].toString());
                if (rh.size() > stride)
                    throw Error("Data patch row hex exceeds stride");
                out.replace(rowStart, rh.size(), rh);
            }
            for (const auto &fv : rObj["fields"].toArray()) {
                const auto fObj = fv.toObject();
                const qsizetype fOff = qsizetype(number(fObj, "offset", stride - 1));
                writeTypedField(out, rowStart + fOff, fObj);
            }
        }
    }
    for (const auto &bv : p["bytePatches"].toArray()) {
        const auto bObj = bv.toObject();
        const qsizetype bOff = qsizetype(number(bObj, "offset", 0x2000000));
        writeTypedField(out, bOff, bObj.contains("hex")
                                       ? QJsonObject{{"type", "hex"}, {"value", bObj["hex"]}}
                                       : bObj);
    }
    if (out.isEmpty())
        throw Error("Data patch " + id + " produced 0 bytes");

    if (container.isEmpty()) {
        if (!tail && sz > 0) {
            if (out.size() > sz)
                throw Error(QString("Data patch %1 (%2 bytes) exceeds declared size (%3 bytes)")
                                .arg(id).arg(out.size()).arg(sz));
            if (out.size() < sz && p.contains("padByte")) {
                const int pb = int(number(p, "padByte", 255));
                out.append(QByteArray(qsizetype(sz) - out.size(), char(pb)));
            }
        }
        return out;
    }
    if (container == "lha") {
        QByteArray rebuilt = off >= 0 ? LhaMember::read(rom.bytes(), qsizetype(off)).rebuild(rom, out)
                                      : buildLevel0Lh5(p["lhaName"].toString(), out);
        if (tail) {
            if (p["envelope"].toBool(false)) {
                QByteArray env(4, 0);
                put32(env, 0, quint32(rebuilt.size() + 1));
                return env + rebuilt + char(0);
            }
            return rebuilt + char(0);
        }
        if (sz <= 0 || rebuilt.size() > sz)
            throw Error(QString("Data patch %1 LHA repack (%2 bytes) exceeds slot capacity (%3 bytes); "
                                "use allocation:\"romTail\" with repoint")
                            .arg(id).arg(rebuilt.size()).arg(sz));
        if (rebuilt.size() < sz)
            rebuilt.append(QByteArray(qsizetype(sz) - rebuilt.size(), char(0)));
        return rebuilt;
    }
    if (container == "lzss") {
        if (tail) {
            const auto enc = encodeLzss(out);
            if (decodeLzss(enc, out.size()) != out)
                throw Error("LZSS encoder readback failed on " + id);
            QByteArray hdr(8, 0);
            put32(hdr, 0, quint32(enc.size() + 4));
            put32(hdr, 4, quint32(out.size()));
            return hdr + enc;
        }
        return Resource::load(rom, qsizetype(off), qsizetype(sz)).container(out);
    }
    throw Error("Unsupported data patch container: " + container + " (expected lha or lzss)");
}

// A named relocated replacement also owns a bounded jump at the retail entry.
// Use the regular fixed patch path for overlap, baseline and reopen checks.
static QJsonObject fixedUserPatch(const QJsonObject &patch) {
    if (!patch["enabled"].toBool(true) || patch.contains("module") || isShiftablePatch(patch))
        return {};
    if (!patch.contains("owner"))
        return isExpansionPakPatch(patch) ? QJsonObject{} : patch;
    const auto member = verifiedTuMember(patch["owner"].toString());
    if (!isExpansionPakPatch(patch)) {
        if (patch["offset"].toInteger() != member.start || patch["size"].toInteger() != member.size ||
            patch["address"].toInteger() != member.address || patch.contains("dataParts") ||
            patch["expectedSha256"].toString().toLatin1() != member.digest)
            throw Error("Named patch allocation disagrees with the retail member " + member.symbol);
        return patch;
    }
    if (member.size < 8)
        throw Error("Retail member cannot hold a jump and delay slot: " + member.symbol);
    return {{"id", patch["id"]}, {"language", "asm"},
            {"source", "j " + patch["entry"].toString() + "\nnop\n"},
            {"offset", qint64(member.start)}, {"address", qint64(member.address)},
            {"size", qint64(member.size)}, {"expectedSha256", QString::fromLatin1(member.digest)}};
}

ExportPlan::Ranges enabledUserPatchRanges(const QJsonArray &patches) {
    ExportPlan::Ranges out;
    for (const auto &v : patches) {
        const auto p = fixedUserPatch(v.toObject());
        if (p.isEmpty())
            continue;
        if (!isRomTailPatch(p) && p.contains("offset") && p.contains("size")) {
            const qint64 start = parsePatchInteger(p["offset"], -1);
            const qint64 size = parsePatchInteger(p["size"], -1);
            if (start >= 0 && size > 0 && start < 0x2800000)
                out.append({qsizetype(start), qsizetype(start + size)});
        }
        for (const auto &dv : p["dataParts"].toArray()) {
            const auto dp = dv.toObject();
            const qint64 dStart = parsePatchInteger(dp["offset"], -1);
            const qint64 dSize = parsePatchInteger(dp["size"], -1);
            if (dStart >= 0 && dSize > 0 && dStart < 0x2800000)
                out.append({qsizetype(dStart), qsizetype(dStart + dSize)});
        }
        for (const auto &rv : p["repoint"].toArray()) {
            const auto rp = rv.toObject();
            const qint64 rOff = parsePatchInteger(rp["offset"], -1);
            if (rOff >= 0 && rOff < 0x2800000)
                out.append({qsizetype(rOff), qsizetype(rOff + 4)});
            const QString kind = rp["kind"].toString("rom32");
            if (kind == "luiAddiu" || kind == "luiOri") {
                const qint64 lo = rp.contains("lowOffset") ? parsePatchInteger(rp["lowOffset"], -1)
                                                           : (rOff + 4);
                if (lo >= 0 && lo < 0x2800000)
                    out.append({qsizetype(lo), qsizetype(lo + 4)});
            }
        }
    }
    return out;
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
        "enabled",     "container",         "stride",        "count",
        "rows",        "bytePatches",       "padByte",       "repoint",
        "envelope",    "lhaName", "shiftable", "unit"};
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
        const bool dataPatch = isDataPatch(p);
        if (!dataPatch && ((lang != "c" && lang != "asm") || !p["source"].isString() ||
                           p["source"].toString().trimmed().isEmpty()))
            throw Error("Code patch " + id + " needs C, assembly, or hex/data source");
        if (p.contains("enabled") && !p["enabled"].isBool())
            throw Error("Invalid code patch enabled flag");
        if (p.contains("shiftable") && !p["shiftable"].isBool())
            throw Error("Invalid shiftable flag");
        if (isShiftablePatch(p)) {
            checkC(p["source"].toString(), {}, !p.contains("unit"));
            continue;
        }
        if (p.contains("padWithNop") && !p["padWithNop"].isBool())
            throw Error("Invalid code patch padWithNop flag");
        if (p.contains("allocation")) {
            const auto alloc = p["allocation"].toString();
            if (alloc != "fixed" && alloc != "expansionPak" && alloc != "romTail")
                throw Error("Unknown patch allocation: " + alloc +
                            " (expected fixed, expansionPak, or romTail)");
            if (alloc == "romTail" && !dataPatch)
                throw Error("allocation:\"romTail\" is supported on language:\"hex\" or \"data\" patches");
        }
        if (dataPatch) {
            if (isExpansionPakPatch(p) || p.contains("module") || p.contains("owner") ||
                p.contains("dataParts"))
                throw Error("Hex/data patch " + id +
                            " supports allocation:\"fixed\" or \"romTail\"");
            const bool hasSrc = p.contains("source") && !p["source"].toString().trimmed().isEmpty();
            const bool hasRows = p.contains("rows") && p["rows"].isArray() && !p["rows"].toArray().isEmpty();
            const bool hasBytePatches = p.contains("bytePatches") && p["bytePatches"].isArray() &&
                                        !p["bytePatches"].toArray().isEmpty();
            if (!hasSrc && !hasRows && !hasBytePatches)
                throw Error("Hex/data patch " + id +
                            " needs source (hex string), rows (with stride), or bytePatches");
            if (hasSrc)
                parsePatchHexBytes(p["source"].toString());
            const QString container = p["container"].toString().trimmed().toLower();
            if (!container.isEmpty() && container != "lha" && container != "lzss")
                throw Error("Unknown data patch container: " + container + " (expected lha or lzss)");
            if (isRomTailPatch(p)) {
                if (p.contains("expectedSha256"))
                    throw Error("romTail patch " + id +
                                " must not set top-level expectedSha256; put expectedSha256 on repoint entries");
            } else {
                const auto start = number(p, "offset", 0x7fffffff);
                const auto size = number(p, "size", 0x2000000);
                if (start < 0x40 || size < 1)
                    throw Error("Data patch requires offset >= 0x40 and size >= 1");
                if (!sha256Pattern.match(p["expectedSha256"].toString()).hasMatch())
                    throw Error("Data patch needs expectedSha256 (or pass autoExpectedSha256:true)");
            }
            if (p.contains("repoint")) {
                if (!isRomTailPatch(p) || !p["repoint"].isArray())
                    throw Error("repoint is supported as an array on allocation:\"romTail\" patches");
                for (const auto &rv : p["repoint"].toArray()) {
                    if (!rv.isObject())
                        throw Error("Each repoint entry must be an object");
                    const auto rp = rv.toObject();
                    const auto rOff = number(rp, "offset", 0x7fffffff);
                    if (rOff < 0x40 || (rOff % 4) != 0)
                        throw Error("repoint offset must be word-aligned >= 0x40");
                    const QString kind = rp["kind"].toString("rom32");
                    if (kind != "rom32" && kind != "resourceKey" && kind != "luiAddiu" &&
                        kind != "luiOri")
                        throw Error("Unsupported repoint kind: " + kind +
                                    " (expected rom32, resourceKey, luiAddiu, or luiOri)");
                    if (!sha256Pattern.match(rp["expectedSha256"].toString()).hasMatch())
                        throw Error("Each repoint entry needs expectedSha256 (or pass autoExpectedSha256:true)");
                    if (kind == "luiAddiu" || kind == "luiOri") {
                        const auto lo = rp.contains("lowOffset") ? number(rp, "lowOffset", 0x7fffffff)
                                                                 : (rOff + 4);
                        if (lo < 0x40 || (lo % 4) != 0)
                            throw Error("repoint lowOffset must be word-aligned >= 0x40");
                        if (rp.contains("lowOffset") && lo != rOff + 4 &&
                            !sha256Pattern.match(rp["expectedLowSha256"].toString()).hasMatch())
                            throw Error("Non-adjacent repoint lowOffset needs expectedLowSha256");
                    }
                }
            }
            continue;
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
    shiftableOverrides(value.toArray());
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
        if (p.contains("owner") && !mod.entries.contains(p["entry"].toString()))
            throw Error("Missing relocated C entry: " + p["entry"].toString());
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
    if (p["language"].toString() == "c")
        collectPackagedAcceptedIncludes(p["source"].toString(), includes);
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

void putUserPatch(QJsonArray &patches, const QJsonObject &patch) {
    for (qsizetype i = 0; i < patches.size(); ++i)
        if (patches.at(i).toObject()["id"] == patch["id"]) {
            patches[i] = patch;
            return;
        }
    patches.append(patch);
}

bool userPatchBytesMatch(const QJsonObject &span, const QByteArray &image, const QByteArray &baseline) {
    const auto start = number(span, "offset", 0x7fffffff);
    const auto size = number(span, "size", 0x2000000);
    const auto expected = span["expectedSha256"].toString().toLatin1().toLower();
    const auto matches = [&](const QByteArray &bytes) {
        return start + size <= bytes.size() && sha256(bytes.mid(start, size)) == expected;
    };
    return matches(image) || (!baseline.isEmpty() && matches(baseline));
}

qsizetype appendRomTailPatch(QByteArray &image, const QJsonObject &p, const QByteArray &payload) {
    const auto id = p["id"].toString();
    const auto before = image.size();
    const qsizetype alignedOffset =
        (std::max<qsizetype>(0x2800000, image.size()) + 15) & ~qsizetype(15);
    if (quint64(alignedOffset) + payload.size() > 0x4000000ULL)
        throw Error("romTail patch " + id + " exceeds 64 MB cartridge space");
    if (image.size() < alignedOffset)
        image.append(QByteArray(alignedOffset - image.size(), char(-1)));
    image.append(payload);
    if (image.size() % 4)
        image.append(QByteArray(4 - (image.size() % 4), char(-1)));
    for (const auto &rv : p["repoint"].toArray()) {
        const auto rp = rv.toObject();
        const qsizetype rOff = qsizetype(number(rp, "offset", 0x7fffffff));
        const QString kind = rp["kind"].toString("rom32");
        const qint64 addend = parsePatchInteger(rp["addend"], 0);
        const bool adjacentPair =
            (kind == "luiAddiu" || kind == "luiOri") &&
            (!rp.contains("lowOffset") ||
             number(rp, "lowOffset", 0x7fffffff) == rOff + 4);
        const qsizetype checkLen = adjacentPair ? 8 : 4;
        if (rOff + checkLen > before ||
            sha256(image.mid(rOff, checkLen)) !=
                rp["expectedSha256"].toString().toLatin1().toLower())
            throw Error("romTail repoint on " + id +
                        " conflicts with ROM bytes at z64 0x" +
                        QString::number(rOff, 16));
        const quint32 targetVal =
            quint32((kind == "resourceKey" ? (alignedOffset - 0x594280)
                                           : alignedOffset) +
                    addend);
        if (kind == "rom32" || kind == "resourceKey") {
            put32(image, rOff, targetVal);
        } else {
            const qsizetype loOff =
                rp.contains("lowOffset")
                    ? qsizetype(number(rp, "lowOffset", 0x7fffffff))
                    : (rOff + 4);
            if (!adjacentPair) {
                if (loOff + 4 > before ||
                    sha256(image.mid(loOff, 4)) !=
                        rp["expectedLowSha256"].toString().toLatin1().toLower())
                    throw Error("romTail repoint lowOffset on " + id +
                                " conflicts with ROM bytes at z64 0x" +
                                QString::number(loOff, 16));
            }
            const quint16 hi =
                kind == "luiAddiu"
                    ? quint16((targetVal + 0x8000U) >> 16)
                    : quint16(targetVal >> 16);
            const quint16 lo = quint16(targetVal & 0xffffU);
            put32(image, rOff, (u32(image, rOff) & 0xffff0000U) | hi);
            put32(image, loOff, (u32(image, loOff) & 0xffff0000U) | lo);
        }
    }
    return alignedOffset;
}

UserExtensionBuild addUserExpansionPak(ExportPlan &plan, const QJsonArray &patches,
                                       const Compiler &compiler, const QString &directory,
                                       QStringList &report) {
    validateUserPatches(patches);
    const auto extBuild = buildUserExpansionPak(patches, compiler, directory);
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

    return extBuild;
}

void addUserPatches(ExportPlan &plan, const QJsonArray &patches, const Compiler &compiler,
                    const QString &directory, QStringList &report,
                    const UserExtensionBuild &extBuild, const QByteArray &baselineRom,
                    QVector<QPair<qsizetype, QByteArray>> *prePatchSnapshots) {
    const auto extSymbols = extBuild.exportedSymbols;
    QStringList prerequisites{"scene-logic"};
    if (extBuild.moduleCount) prerequisites << "user-extension";
    if (hasEnabledShiftablePatches(patches)) prerequisites << "shiftable-scopes";
    QVector<ExportRange> used;
    QString lastRomTailStep;
    for (const auto &value : patches) {
        const auto p = fixedUserPatch(value.toObject());
        if (p.isEmpty())
            continue;
        const auto id = p["id"].toString();
        if (isDataPatch(p)) {
            const bool tail = isRomTailPatch(p);
            ExportPlan::Ranges patchRanges;
            if (!tail) {
                const auto start = number(p, "offset", 0x7fffffff);
                const auto size = number(p, "size", 0x2000000);
                patchRanges.append({qsizetype(start), qsizetype(start + size)});
            } else {
                for (const auto &rv : p["repoint"].toArray()) {
                    const auto rp = rv.toObject();
                    const auto rOff = qsizetype(number(rp, "offset", 0x7fffffff));
                    const QString kind = rp["kind"].toString("rom32");
                    if ((kind == "luiAddiu" || kind == "luiOri") &&
                        (!rp.contains("lowOffset") || number(rp, "lowOffset", 0x7fffffff) == rOff + 4)) {
                        patchRanges.append({rOff, rOff + 8});
                    } else {
                        patchRanges.append({rOff, rOff + 4});
                        if (kind == "luiAddiu" || kind == "luiOri") {
                            const auto lo = qsizetype(number(rp, "lowOffset", 0x7fffffff));
                            patchRanges.append({lo, lo + 4});
                        }
                    }
                }
            }
            for (const auto &r : patchRanges) {
                for (const auto &other : used)
                    if (r.begin < other.end && other.begin < r.end)
                        throw Error("Data patch " + id + " overlaps another enabled patch");
                used.append(r);
            }
            QStringList dependencies = prerequisites;
            if (tail && !lastRomTailStep.isEmpty() && !dependencies.contains(lastRomTailStep))
                dependencies.append(lastRomTailStep);
            const auto after = p["after"].toString();
            if (!after.isEmpty() && !dependencies.contains(after))
                dependencies.append(after);
            const auto step = "user-" + id;
            if (tail)
                lastRomTailStep = step;
            plan.add(
                step, dependencies,
                [=, &report](QByteArray &image) {
                    const Rom working = Rom::fromBytes(image);
                    if (tail) {
                        const auto payload = materializeDataPatchBytes(p, working);
                        const auto alignedOffset = appendRomTailPatch(image, p, payload);
                        report << QString("Allocated %1 patch %2 at ROM tail z64 0x%3 (%4 bytes)")
                                      .arg(p["language"].toString(), id)
                                      .arg(alignedOffset, 0, 16)
                                      .arg(payload.size());
                    } else {
                        const auto start = qsizetype(number(p, "offset", 0x7fffffff));
                        const auto size = qsizetype(number(p, "size", 0x2000000));
                        const auto expected = p["expectedSha256"].toString().toLatin1().toLower();
                        if (!userPatchBytesMatch(p, image, after.isEmpty() ? QByteArray{} : baselineRom))
                            throw Error(
                                QString("Data patch %1 conflicts with the current ROM bytes at z64 "
                                        "0x%2 (expected %3, current %4%5)")
                                    .arg(id)
                                    .arg(start, 0, 16)
                                    .arg(QString::fromLatin1(expected.left(12)),
                                         start + size <= image.size()
                                             ? QString::fromLatin1(
                                                   sha256(image.mid(start, size)).left(12))
                                             : QStringLiteral("out-of-range"),
                                         after.isEmpty()
                                             ? QStringLiteral("; if modified by an earlier export "
                                                              "step, set \"after\": \"<step>\"")
                                             : QString()));
                        if (prePatchSnapshots && start + size <= image.size())
                            prePatchSnapshots->append({start, image.mid(start, size)});
                        const auto payload = materializeDataPatchBytes(p, working);
                        image.replace(start, payload.size(), payload);
                        report << QString("Applied %1 patch %2 at z64 0x%3 (%4 bytes)")
                                      .arg(p["language"].toString(), id)
                                      .arg(start, 0, 16)
                                      .arg(payload.size());
                    }
                },
                patchRanges);
            if (!after.isEmpty() && !patchRanges.isEmpty())
                plan.compose(step, after, patchRanges);
            continue;
        }
        const auto start = number(p, "offset", 0x7fffffff), size = number(p, "size", 0x800000);
        const auto address = quint32(number(p, "address", 0xffffffff));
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
        QStringList dependencies = prerequisites;
        const auto after = p["after"].toString();
        if (!after.isEmpty() && !dependencies.contains(after))
            dependencies.append(after);
        const auto step = "user-" + id;
        plan.add(
            step, dependencies,
            [=, &compiler, &report](QByteArray &image) {
                const auto expected = p["expectedSha256"].toString().toLatin1().toLower();
                if (!userPatchBytesMatch(p, image, after.isEmpty() ? QByteArray{} : baselineRom))
                    throw Error(
                        QString("Code patch %1 conflicts with the current ROM bytes at z64 0x%2 "
                                "(expected %3, current %4%5)")
                            .arg(id)
                            .arg(start, 0, 16)
                            .arg(QString::fromLatin1(expected.left(12)),
                                 start + size <= image.size()
                                     ? QString::fromLatin1(sha256(image.mid(start, size)).left(12))
                                     : QStringLiteral("out-of-range"),
                                 after.isEmpty()
                                     ? QStringLiteral("; if modified by an earlier export step "
                                                      "such as class-runtime, set \"after\": "
                                                      "\"<step>\"")
                                     : QString()));
                for (const auto &dv : p["dataParts"].toArray()) {
                    const auto dp = dv.toObject();
                    const auto dStart = number(dp, "offset", 0x7fffffff);
                    if (!userPatchBytesMatch(dp, image, after.isEmpty() ? QByteArray{} : baselineRom))
                        throw Error("Code patch " + id + " " + dp["section"].toString() +
                                    " conflicts with the current ROM bytes at z64 0x" +
                                    QString::number(dStart, 16));
                }
                const auto compiled = compileUserPatch(p, compiler, directory, extSymbols);
                const auto bytes = fitUserPatch(p, compiled);
                const auto dataFitted = fitUserPatchDataParts(p, compiled);
                if (prePatchSnapshots && start + bytes.size() <= image.size())
                    prePatchSnapshots->append({start, image.mid(start, bytes.size())});
                image.replace(start, bytes.size(), bytes);
                for (const auto &dv : p["dataParts"].toArray()) {
                    const auto dp = dv.toObject();
                    const auto sec = dp["section"].toString();
                    const auto dStart = number(dp, "offset", 0x7fffffff);
                    const auto secBytes = dataFitted.value(sec);
                    if (prePatchSnapshots && dStart + secBytes.size() <= image.size())
                        prePatchSnapshots->append({dStart, image.mid(dStart, secBytes.size())});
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
