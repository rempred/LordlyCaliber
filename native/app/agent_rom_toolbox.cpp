#include "app/agent_common.h"
#include "app/agent_operations.h"
#include "app/agent_rom_sources.h"
#include "app/agent_schema.h"
#include "app/agent_symbol_index.h"
#include "engine/archive.h"
#include "engine/project.h"
#include "engine/resource.h"
#include "engine/text.h"
#include "rebuild/compiler.h"
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>

namespace lordly {
namespace {

QJsonValue decodeSchemaField(const QByteArray &rowBytes, const QJsonObject &f) {
    const int off = agentBoundedInt(f["offset"], "schema.offset", 0, int(rowBytes.size()));
    const QString type = f["type"].toString("u8").trimmed().toLower();
    auto need = [&](int len) {
        if (off + len > rowBytes.size())
            throw Error(QString("Schema field \"%1\" at +%2 (%3 bytes) exceeds stride (%4 bytes)")
                            .arg(f["name"].toString(), QString::number(off), QString::number(len),
                                 QString::number(rowBytes.size())));
    };
    if (type == "u8") {
        need(1);
        return int(u8(rowBytes, off));
    }
    if (type == "s8") {
        need(1);
        return int(qint8(u8(rowBytes, off)));
    }
    if (type == "u16") {
        need(2);
        return int(u16(rowBytes, off));
    }
    if (type == "s16") {
        need(2);
        return int(qint16(u16(rowBytes, off)));
    }
    if (type == "u32") {
        need(4);
        return qint64(u32(rowBytes, off));
    }
    if (type == "s32") {
        need(4);
        return qint64(qint32(u32(rowBytes, off)));
    }
    if (type == "ptr") {
        need(4);
        const quint32 v = u32(rowBytes, off);
        return QString("0x%1").arg(v, 8, 16, QChar('0'));
    }
    if (type == "f32" || type == "float") {
        need(4);
        const float fv = std::bit_cast<float>(u32(rowBytes, off));
        return std::isfinite(fv) ? QJsonValue(double(fv)) : QJsonValue(QJsonValue::Null);
    }
    const int len = f.contains("size")
                        ? agentBoundedInt(f["size"], "schema.size", 1, int(rowBytes.size()) - off)
                        : (int(rowBytes.size()) - off);
    need(len);
    const QByteArray slice = rowBytes.mid(off, len);
    if (type == "hex")
        return QString::fromLatin1(slice.toHex());
    if (type == "ascii") {
        QByteArray trimmed = slice;
        const int z = trimmed.indexOf('\0');
        if (z >= 0)
            trimmed.truncate(z);
        return QString::fromLatin1(trimmed);
    }
    if (type == "shiftjis" || type == "text") {
        QByteArray trimmed = slice;
        const int z = trimmed.indexOf('\0');
        if (z >= 0)
            trimmed.truncate(z);
        return decodeText(trimmed);
    }
    throw Error("Unsupported schema field type: " + type +
                " (expected u8, s8, u16, s16, u32, s32, f32, ptr, hex, ascii, or shiftjis)");
}

Rom resolveSourceRom(Project &p, const QJsonObject &o, const QString &tools) {
    const QString src = o["source"].toString("rom").trimmed().toLower();
    if (src == "rom")
        return p.runtimeRom();
    if (src == "staged") {
        QTemporaryDir buildDir(QDir(QDir::tempPath()).filePath("lordly-staged-read-XXXXXX"));
        if (!buildDir.isValid())
            throw Error("Cannot create temporary staged build directory");
        const auto built = rebuild(p, tools, buildDir.path());
        return Rom::fromBytes(built.image, "staged build");
    }
    throw Error("source must be \"rom\" or \"staged\"");
}

QJsonObject agentFormatDataSlice(const QByteArray &bytes, const QJsonObject &o) {
    QJsonObject out = agentBinaryJson(bytes);
    out["hex"] = QString::fromLatin1(bytes.toHex());
    const bool hasSchema =
        o.contains("schema") && o["schema"].isArray() && !o["schema"].toArray().isEmpty();
    if (!o.contains("stride") && !hasSchema && !o.contains("count") && !o.contains("rowOffset") &&
        !o.contains("page"))
        return out;
    const int rowOffset = o.contains("rowOffset") ? agentBoundedInt(o["rowOffset"], "rowOffset", 0,
                                                                    std::max(0, int(bytes.size())))
                                                  : 0;
    int stride = o.contains("stride")
                     ? agentBoundedInt(o["stride"], "stride", 1, std::max(1, int(bytes.size())))
                 : hasSchema ? std::max(1, int(bytes.size()) - rowOffset)
                             : 1;
    const int avail = std::max(0, int(bytes.size()) - rowOffset);
    const int maxRows = avail / stride;
    const int count = o.contains("count")
                          ? agentBoundedInt(o["count"], "count", 0, std::max(0, maxRows))
                      : o.contains("page") ? maxRows
                                           : std::min(maxRows, 1024);
    const auto page = o["page"].toObject();
    const int first =
        page.isEmpty() ? 0 : int(std::min<qint64>(count, agentInt(page["start"], "page.start")));
    const int end =
        page.isEmpty()
            ? count
            : int(std::min<qint64>(count, first + agentInt(page["limit"], "page.limit")));
    if (!page.isEmpty())
        out["total"] = count;
    else if (count < maxRows)
        out["truncated"] = true;
    const QJsonArray schema = o["schema"].toArray();
    QJsonArray rows;
    for (int r = first; r < end; ++r) {
        const int at = rowOffset + r * stride;
        const QByteArray slice = bytes.mid(at, stride);
        QJsonObject rowObj{{"row", r}, {"offset", at}, {"hex", QString::fromLatin1(slice.toHex())}};
        if (hasSchema) {
            QJsonObject fieldsObj;
            for (const auto &fv : schema) {
                if (!fv.isObject())
                    throw Error("Each schema entry must be an object with name, offset, and type");
                const auto f = fv.toObject();
                const QString name = agentReqStr(f, "name");
                fieldsObj[name] = decodeSchemaField(slice, f);
            }
            rowObj["fields"] = fieldsObj;
        }
        rows.append(rowObj);
    }
    out["rowOffset"] = rowOffset;
    out["stride"] = stride;
    out["totalRows"] = maxRows;
    out["rows"] = rows;
    return out;
}

QJsonValue assets(AgentExecutionContext &ctx, const QJsonObject &o) {
    return namedRomAssets(ctx.project.runtimeRom(), o["query"].toString());
}

QJsonValue romToolbox(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    const QString op = o["op"].toString();
    const auto &root = ctx.library;
    const auto &tools = ctx.tools;
    if (op == "bytes") {
        const Rom rom = resolveSourceRom(p, o, tools);
        const auto &data = rom.bytes();
        const qint64 start = agentInt(o["offset"], "offset");
        const qint64 size = agentInt(o["size"], "size");
        if (start < 0 || size <= 0 || start + size > data.size())
            throw Error("Requested range outside ROM");
        auto formatted = agentFormatDataSlice(data.mid(qsizetype(start), qsizetype(size)), o);
        formatted["offset"] = start;
        formatted["offsetHex"] = QString("0x%1").arg(start, 0, 16);
        formatted["source"] = o["source"].toString("rom");
        return formatted;
    }

    if (op == "asset") {
        const Rom rom = resolveSourceRom(p, o, tools);
        std::optional<LhaMember> member;
        if (o.contains("name") && !o["name"].toString().trimmed().isEmpty()) {
            member = LhaMember::find(rom, o["name"].toString().trimmed());
        } else {
            member = LhaMember::read(rom.bytes(), qsizetype(agentInt(o["offset"], "offset")));
        }
        const QByteArray decoded = member->decode(rom);
        auto formatted = agentFormatDataSlice(decoded, o);
        formatted["name"] = member->name;
        formatted["offset"] = qint64(member->offset);
        formatted["offsetHex"] = QString("0x%1").arg(member->offset, 0, 16);
        formatted["headerSize"] = qint64(member->headerSize);
        formatted["storedSize"] = qint64(member->storedSize);
        formatted["slotSize"] = qint64(member->headerSize + member->storedSize);
        formatted["compressed"] = member->compressed;
        formatted["source"] = o["source"].toString("rom");
        return formatted;
    }

    if (op == "lzss") {
        const Rom rom = resolveSourceRom(p, o, tools);
        const qint64 start = agentInt(o["offset"], "offset");
        if (start < 0 || start + 8 > rom.bytes().size())
            throw Error("LZSS offset outside ROM");
        const quint32 payloadField = u32(rom.bytes(), qsizetype(start));
        const qint64 minAlloc = 4 + qint64(payloadField);
        const qint64 alloc = o.contains("size") ? agentInt(o["size"], "size") : minAlloc;
        const auto res = Resource::load(rom, qsizetype(start), qsizetype(alloc));
        auto formatted = agentFormatDataSlice(res.decoded, o);
        formatted["offset"] = start;
        formatted["offsetHex"] = QString("0x%1").arg(start, 0, 16);
        formatted["compressedBytes"] = qint64(payloadField) - 4;
        formatted["slotSize"] = alloc;
        formatted["slackBytes"] = alloc - minAlloc;
        formatted["source"] = o["source"].toString("rom");
        return formatted;
    }

    if (op == "rom.map") {
        const Rom &rom = p.runtimeRom();
        const QByteArray &data = rom.bytes();
        const qint64 winStart = o.contains("offset") ? agentInt(o["offset"], "offset") : 0;
        const qint64 winEnd =
            o.contains("size")
                ? std::min<qint64>(data.size(), winStart + agentInt(o["size"], "size"))
                : qint64(data.size());
        if (winStart < 0 || winEnd <= winStart || winStart >= data.size())
            throw Error("Invalid rom.map range");
        const QString filter = o["filter"].toString("all").trimmed().toLower();
        if (filter != "all" && filter != "free" && filter != "lha" && filter != "owned")
            throw Error("rom.map filter must be all, free, lha, or owned");
        const int minFree = o.contains("minFreeBytes")
                                ? agentBoundedInt(o["minFreeBytes"], "minFreeBytes", 16, 0x1000000)
                                : 128;

        const auto &owned = agentOwnedSpans();
        QJsonArray ownedJson;
        if (filter == "all" || filter == "owned") {
            for (const auto &sp : owned) {
                if (sp.start < winEnd && winStart < sp.end) {
                    ownedJson.append(QJsonObject{{"kind", sp.kind},
                                                 {"group", sp.group},
                                                 {"name", sp.name},
                                                 {"start", sp.start},
                                                 {"end", sp.end},
                                                 {"size", sp.end - sp.start},
                                                 {"startHex", QString("0x%1").arg(sp.start, 0, 16)},
                                                 {"endHex", QString("0x%1").arg(sp.end, 0, 16)}});
                }
            }
        }

        QJsonArray lhaJson;
        if (filter == "all" || filter == "lha") {
            for (const auto &av : namedRomAssets(rom)) {
                const auto a = av.toObject();
                const qint64 aOff = a["offset"].toInteger();
                const qint64 aEnd =
                    aOff + a["headerSize"].toInteger() + a["storedSize"].toInteger();
                if (aOff < winEnd && winStart < aEnd)
                    lhaJson.append(a);
            }
        }

        QJsonArray freeJson;
        if (filter == "all" || filter == "free") {
            const qint64 scanStart = std::max<qint64>(0x101000LL, (winStart + 3) & ~qint64(3));
            const qint64 scanEnd = std::min<qint64>(0x2800000LL, winEnd);
            auto overlapsOwned = [&](qint64 a, qint64 b) {
                for (const auto &sp : owned)
                    if (a < sp.end && sp.start < b)
                        return true;
                return false;
            };
            qint64 i = scanStart;
            while (i < scanEnd) {
                const char fill = data[qsizetype(i)];
                if (fill != char(-1) && fill != char(0)) {
                    i += 4;
                    continue;
                }
                qint64 j = i + 1;
                while (j < scanEnd && data[qsizetype(j)] == fill)
                    ++j;
                const qint64 alignedStart = (i + 15) & ~qint64(15);
                const qint64 alignedEnd = j & ~qint64(15);
                if (alignedEnd - alignedStart >= minFree &&
                    !overlapsOwned(alignedStart, alignedEnd) && freeJson.size() < 256) {
                    freeJson.append(QJsonObject{
                        {"start", alignedStart},
                        {"end", alignedEnd},
                        {"size", alignedEnd - alignedStart},
                        {"startHex", QString("0x%1").arg(alignedStart, 0, 16)},
                        {"endHex", QString("0x%1").arg(alignedEnd, 0, 16)},
                        {"fillByte", quint8(fill) == 0xff ? "0xff" : "0x00"},
                        {"region", alignedStart < 0x27c5500 ? "cartridgeBodyPadding"
                                                            : "descriptorTailPadding"}});
                }
                i = (j + 3) & ~qint64(3);
            }
            const qint64 tailStart =
                (std::max<qint64>(0x2800000LL, data.size()) + 15) & ~qint64(15);
            if (tailStart < 0x4000000LL && winEnd >= 0x2800000LL) {
                freeJson.append(QJsonObject{{"start", tailStart},
                                            {"end", qint64(0x4000000LL)},
                                            {"size", qint64(0x4000000LL) - tailStart},
                                            {"startHex", QString("0x%1").arg(tailStart, 0, 16)},
                                            {"endHex", "0x4000000"},
                                            {"fillByte", "romTail"},
                                            {"region", "cartridgeTailExpansion"}});
            }
        }

        const qint64 tailUsed = std::max<qint64>(0, qint64(data.size()) - 0x2800000LL);
        return QJsonObject{
            {"romBytes", qint64(data.size())},
            {"vanillaRom", rom.isVanillaRetail()},
            {"windowStart", winStart},
            {"windowEnd", winEnd},
            {"cartridgeTailStart", qint64(0x2800000LL)},
            {"cartridgeTailMax", qint64(0x4000000LL)},
            {"cartridgeTailUsedBytes", tailUsed},
            {"cartridgeTailFreeBytes",
             std::max<qint64>(0, 0x4000000LL - std::max<qint64>(0x2800000LL, data.size()))},
            {"ownedSpans", ownedJson},
            {"lhaArchives", lhaJson},
            {"freePaddingRuns", freeJson}};
    }

    if (op == "rom.diff") {
        const QByteArray &base = p.runtimeRom().bytes();
        QByteArray cand;
        QString candSource;
        if (o.contains("candidateRom") && !o["candidateRom"].toString().trimmed().isEmpty()) {
            const QString cPath = QFileInfo(o["candidateRom"].toString()).absoluteFilePath();
            cand = Rom::open(cPath).bytes();
            candSource = cPath;
        } else {
            QTemporaryDir buildDir(QDir(QDir::tempPath()).filePath("lordly-romdiff-XXXXXX"));
            if (!buildDir.isValid())
                throw Error("Cannot create temporary rom.diff build directory");
            cand = rebuild(p, tools, buildDir.path()).image;
            candSource = "staged project build";
        }
        const int maxSpans = o.contains("maxSpans")
                                 ? agentBoundedInt(o["maxSpans"], "maxSpans", 1, 4096)
                             : o.contains("page") ? std::numeric_limits<int>::max()
                                                  : 256;
        const auto page = o["page"].toObject();
        const qint64 first = page.isEmpty() ? 0 : agentInt(page["start"], "page.start");
        const qint64 end =
            page.isEmpty()
                ? maxSpans
                : std::min<qint64>(maxSpans, first + agentInt(page["limit"], "page.limit"));
        const auto &owned = agentOwnedSpans();
        const auto symbols =
            p.runtimeRom().revision() == 0 ? AgentSymbolIndex::load(root) : nullptr;
        const qsizetype minLen = std::min(base.size(), cand.size());
        QJsonArray spans;
        qint64 totalChangedBytes = 0;
        int totalSpanCount = 0;
        qsizetype i = 0;
        while (i < minLen) {
            if (base[i] == cand[i]) {
                ++i;
                continue;
            }
            const qsizetype s = i;
            while (i < minLen && base[i] != cand[i])
                ++i;
            const qsizetype len = i - s;
            totalChangedBytes += len;
            ++totalSpanCount;
            if (totalSpanCount > first && totalSpanCount <= end) {
                QStringList owners;
                for (const auto &sp : owned)
                    if (s < sp.end && sp.start < s + len)
                        owners << (sp.name.isEmpty() ? sp.group : sp.name);
                owners.removeDuplicates();
                QJsonObject entry{
                    {"offset", qint64(s)},
                    {"offsetHex", QString("0x%1").arg(s, 0, 16)},
                    {"size", qint64(len)},
                    {"beforeHex",
                     QString::fromLatin1(base.mid(s, std::min<qsizetype>(32, len)).toHex())},
                    {"afterHex",
                     QString::fromLatin1(cand.mid(s, std::min<qsizetype>(32, len)).toHex())}};
                if (!owners.isEmpty())
                    entry["owners"] = QJsonArray::fromStringList(owners);
                if (symbols) {
                    for (const auto &reg : symbols->regions()) {
                        if (s >= reg.romOffset && s < reg.romOffset + reg.size) {
                            entry["region"] = reg.name;
                            break;
                        }
                    }
                }
                spans.append(entry);
            }
        }
        if (cand.size() != base.size()) {
            const bool appended = cand.size() > base.size();
            const auto &longer = appended ? cand : base;
            const auto extra = longer.size() - minLen;
            totalChangedBytes += extra;
            ++totalSpanCount;
            if (totalSpanCount > first && totalSpanCount <= end) {
                spans.append(
                    QJsonObject{{"offset", qint64(minLen)},
                                {"offsetHex", QString("0x%1").arg(minLen, 0, 16)},
                                {"size", qint64(extra)},
                                {appended ? "appendedTail" : "removedTail", true},
                                {appended ? "afterHex" : "beforeHex",
                                 QString::fromLatin1(
                                     longer.mid(minLen, std::min<qsizetype>(32, extra)).toHex())}});
            }
        }
        QByteArray crcCheck = cand;
        bool crcValid = false;
        if (crcCheck.size() >= 0x101000) {
            Rom::updateChecksum(crcCheck);
            crcValid = (crcCheck.mid(0x10, 8) == cand.mid(0x10, 8));
        }
        return QJsonObject{{"candidateSource", candSource},
                           {"baseBytes", qint64(base.size())},
                           {"candidateBytes", qint64(cand.size())},
                           {"identical", base == cand},
                           {"changedSpanCount", totalSpanCount},
                           {"changedBytes", totalChangedBytes},
                           {"cic6102ChecksumValid", crcValid},
                           {"truncated", totalSpanCount > maxSpans},
                           {"total", std::min(maxSpans, totalSpanCount)},
                           {"spans", spans}};
    }
    throw Error("No domain handler for " + op);
}
} // namespace

void registerToolboxOperations(AgentRegistry &registry) {
    using namespace agent_schema;
    const AgentPagination rowWindow{AgentPagination::Window, "rows"};
    const AgentPagination spanWindow{AgentPagination::Window, "spans"};
    const AgentPagination mapPage{AgentPagination::RomMap, "items"};
    const auto sliceResponse = [](QJsonObject fields) {
        fields["offset"] = number();
        fields["offsetHex"] = text();
        fields["source"] = text();
        fields["size"] = number();
        fields["sha256"] = text();
        fields["base64"] = text();
        fields["hex"] = text();
        const auto required = fields.keys();
        fields["rows"] = list(
            shape({{"row", number()}, {"offset", number()}, {"hex", text()}, {"fields", object()}},
                  {"row", "offset", "hex"}));
        fields["stride"] = number();
        fields["rowOffset"] = number();
        fields["totalRows"] = number();
        fields["truncated"] = type("boolean");
        return shape(fields, required);
    };

    const auto sliceSchemaItem =
        strictShape({{"name", text()},
                     {"offset", intOrHex()},
                     {"type", options({"u8", "s8", "u16", "s16", "u32", "s32", "f32", "float",
                                       "ptr", "hex", "ascii", "shiftjis", "text"})},
                     {"size", intOrHex()}},
                    {"name", "offset"});
    registry.add(
        "bytes", romToolbox, readOnly, rowWindow,
        "offset and size in normalized z64 ROM (or staged build); returns hex, base64 and "
        "optional typed struct rows",
        {{"offset", intOrHex()},
         {"size", intOrHex()},
         {"source", options({"rom", "staged"})},
         {"stride", intOrHex()},
         {"count", intOrHex()},
         {"rowOffset", intOrHex()},
         {"schema", list(sliceSchemaItem)}},
        {"offset", "size"}, sliceResponse({}), {{"offset", "0x645cc"}, {"size", 36}, {"stride", 12}},
        "Offsets refer to normalized z64 ROM byte order. Returns hex, base64, and optional typed "
        "struct rows. With count, rowOffset or page alone, each row is one byte.");
    registry.add(
        "lzss", romToolbox, readOnly, rowWindow,
        "offset of an OB64 Resource LZSS container; returns decoded hex, base64, slot headroom "
        "and optional typed struct rows",
        {{"offset", intOrHex()},
         {"size", intOrHex()},
         {"source", options({"rom", "staged"})},
         {"stride", intOrHex()},
         {"count", intOrHex()},
         {"rowOffset", intOrHex()},
         {"schema", list(sliceSchemaItem)}},
        {"offset"},
        sliceResponse(
            {{"compressedBytes", number()}, {"slotSize", number()}, {"slackBytes", number()}}),
        {{"offset", "0x2378854"}, {"size", 6408}},
        "Decodes an OB64 Resource LZSS container ([u32 payloadSize, u32 decodedSize, lzss...]).");

    registry.add("assets", assets, readOnly, arrayPage,
                 "optional query; lists named LHA game archives from the input ROM",
                 {{"query", text()}}, {}, list(object()), {});
    registry.add("asset", romToolbox, readOnly, rowWindow,
                 "offset or name of an LHA archive; returns decoded hex, base64, slot headroom and "
                 "optional typed struct rows",
                 {{"offset", intOrHex()},
                  {"name", text()},
                  {"source", options({"rom", "staged"})},
                  {"stride", intOrHex()},
                  {"count", intOrHex()},
                  {"rowOffset", intOrHex()},
                  {"schema", list(sliceSchemaItem)}},
                 {},
                 sliceResponse({{"name", text()},
                                {"headerSize", number()},
                                {"storedSize", number()},
                                {"slotSize", number()},
                                {"compressed", type("boolean")}}),
                 {{"name", "shopcsv.bin"}},
                 "Pass LHA archive header offset (from assets) or archive member name.");
    registry.add(
        "rom.map", romToolbox, readOnly, mapPage,
        "inspect ROM ownership claims, LHA archive slots, 4 MiB padding runs and "
        "0x2800000..0x4000000 cart-tail capacity",
        {{"offset", intOrHex()},
         {"size", intOrHex()},
         {"filter", options({"all", "free", "lha", "owned"})},
         {"minFreeBytes", intOrHex()}},
        {}, object(), {{"filter", "free"}, {"minFreeBytes", 256}},
        "Inspects ROM ownership spans, LHA slots, 4 MiB padding runs, and 0x2800000..0x4000000 "
        "cart-tail free space. Paging selects the filtered collection or combines all three with collection labels.");
    registry.add(
        "rom.diff", romToolbox, readOnly, spanWindow,
        "diff input ROM against candidateRom or staged project build, reporting changed z64 "
        "spans, owners and CIC-6102 CRC",
        {{"candidateRom", text()}, {"maxSpans", intOrHex()}}, {}, object(), {},
        "Diffs input ROM against candidateRom or the staged project build.");
}

} // namespace lordly
