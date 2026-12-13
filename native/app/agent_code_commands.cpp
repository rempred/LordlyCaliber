#include "app/agent_disassembly.h"
#include "app/agent_operations.h"
#include "app/agent_rom_sources.h"
#include "app/agent_schema.h"
#include "app/agent_symbol_index.h"
#include "app/agent_targets.h"
#include "engine/project.h"
#include <QDirIterator>
#include <QFileInfo>
#include <QJsonDocument>
#include <algorithm>
#include <limits>

namespace lordly {
namespace {
QJsonValue regionQuery(const Project &p, const QDir &root, const QJsonObject &o) {
    if (p.runtimeRom().revision() != 0)
        throw Error("The physical source map covers US Rev 0");
    const auto symbols = AgentSymbolIndex::load(root);
    const auto &index = symbols->romIndexDoc();
    QJsonArray result;
    const auto query = o["query"].toString(), kind = o["kind"].toString();
    const auto addressFilter = o.contains("offset") ? agentInt(o["offset"], "offset") : -1;
    const bool single = o["op"] == "region";
    const bool hasName = o.contains("name") && !o["name"].toString().trimmed().isEmpty();
    if (single && !hasName && addressFilter < 0)
        throw Error("region requires name or offset");
    const auto name = hasName ? o["name"].toString().trimmed() : QString();
    for (const auto &v : index["regions"].toArray()) {
        auto r = v.toObject();
        const auto start = r["offset"].toInteger(), size = r["size"].toInteger();
        if (single && hasName && r["name"].toString().compare(name, Qt::CaseInsensitive) != 0 &&
            r["assembly"].toString().compare(name, Qt::CaseInsensitive) != 0)
            continue;
        if (!kind.isEmpty() && kind != r["kind"])
            continue;
        if (addressFilter >= 0 && (addressFilter < start || addressFilter >= start + size))
            continue;
        if (!query.isEmpty() && !r["name"].toString().contains(query, Qt::CaseInsensitive) &&
            !r["assembly"].toString().contains(query, Qt::CaseInsensitive) &&
            !r["kind"].toString().contains(query, Qt::CaseInsensitive))
            continue;
        if (!single) {
            result.append(r);
            continue;
        }
        const auto mappings = regionPlacements(r, index["placements"].toArray());
        r["placements"] = mappings;
        const auto &bytes = p.runtimeRom().bytes();
        if (start + size > bytes.size())
            throw Error("Source region outside this ROM");
        r["sha256"] = QString::fromLatin1(sha256(bytes.mid(start, size)));
        if (r.contains("assembly"))
            r["source"] = regionAssembly(p.runtimeRom(), r, mappings, false, symbols.get());
        else
            r["bytes"] = agentBinaryJson(bytes.mid(start, size));
        return r;
    }
    if (single)
        throw Error(
            hasName
                ? ("Unknown physical ROM region: " + name)
                : QString("No physical ROM region covers offset 0x%1").arg(addressFilter, 0, 16));
    return result;
}

QJsonValue region(AgentExecutionContext &ctx, const QJsonObject &o) {
    return regionQuery(ctx.project, ctx.library, o);
}

QJsonValue assembly(AgentExecutionContext &ctx, const QJsonObject &o) {
    const auto &rom = ctx.project.runtimeRom();
    const auto symbols = rom.revision() == 0 ? AgentSymbolIndex::load(ctx.library) : nullptr;
    const auto name = o["symbol"].toString().trimmed();
    const auto placement = o["placement"].toString().trimmed();
    const qint64 requested = o.contains("size") ? agentInt(o["size"], "size")
                             : o.contains("count")
                                 ? 4LL * agentBoundedInt(o["count"], "count", 1, 4096)
                                 : 0;
    if ((o.contains("size") || o.contains("count")) && requested <= 0)
        throw Error("Invalid instruction range");
    const qint64 address = o.contains("address") ? agentUInt32(o["address"], "RAM address") : -1LL;
    auto choose = [&](QVector<PlacedCodeRange> candidates) {
        if (!placement.isEmpty())
            candidates.removeIf([&](const auto &r) {
                return r.placement.compare(placement, Qt::CaseInsensitive) != 0;
            });
        if (candidates.size() > 1)
            throw Error("Multiple RAM placements match. Specify placement explicitly.");
        if (candidates.isEmpty())
            throw Error(
                "No matching RAM placement for assembly. Check the symbol, offset or placement.");
        return candidates.first();
    };

    QVector<PlacedCodeRange> ranges;
    if (!name.isEmpty()) {
        if (!symbols)
            throw Error("assembly by symbol requires a US Rev 0 ROM");
        if (const auto *target = symbols->findTarget(name)) {
            for (const auto &r : target->ranges)
                if (r.code &&
                    (placement.isEmpty() || !r.placement.compare(placement, Qt::CaseInsensitive)))
                    ranges.append(r);
            if (ranges.isEmpty())
                throw Error("No matching code placement for " + name);
        } else {
            QVector<PlacedCodeRange> candidates;
            for (int i : symbols->findRegionsByName(name))
                candidates += symbols->regions()[i].placements;
            ranges.append(choose(candidates));
        }
        if (requested) {
            ranges.resize(1);
            ranges.first().size = requested;
        } else if (ranges.size() == 1) {
            ranges.first().size = std::min<qint64>(ranges.first().size, 16384);
        }
    } else {
        const auto start = agentInt(o["offset"], "offset");
        const auto size = requested ? requested : 64;
        if (start < 0 || size > rom.bytes().size() - start)
            throw Error("Requested range outside input ROM");
        if (address >= 0 && placement.isEmpty())
            ranges.append(
                {start, quint32(address), size,
                 symbols ? symbols->placementForRange(start, size, quint32(address)) : QString{}});
        else if (symbols)
            ranges.append(choose(symbols->placementsForRomRange(start, size)));
        else
            throw Error("Specify a RAM address for assembly outside US Rev 0");
    }

    QJsonArray result;
    const qint64 delta = address < 0 ? 0 : address - ranges.first().ramAddress;
    if (delta && !placement.isEmpty())
        throw Error("RAM address disagrees with the requested placement");
    for (const auto &r : ranges) {
        const auto base = r.ramAddress + delta;
        if (r.romOffset < 0 || r.size <= 0 || r.size > rom.bytes().size() - r.romOffset)
            throw Error("Requested range outside input ROM");
        if (base < 0 || base + r.size > 0x100000000LL || (r.romOffset | r.size | base) % 4)
            throw Error("Invalid instruction range");
        const auto decoded = disassembleGameBlock(rom.bytes(), r.romOffset, r.size, quint32(base),
                                                  true, symbols.get(), r.placement);
        for (const auto &ins : decoded)
            result.append(ins.json(false));
    }
    return result;
}

QJsonValue lookup(AgentExecutionContext &ctx, const QJsonObject &o) {
    const auto &root = ctx.library;
    QJsonArray result;
    const auto terms = agentReqStr(o, "query").simplified().split(' ', Qt::SkipEmptyParts);
    if (terms.isEmpty())
        throw Error("Supply a search term");
    const QString refFolder = QFileInfo::exists(root.filePath("reference")) ? "reference" : "docs";
    const QDir references(root.filePath(refFolder));
    if (!references.exists())
        throw Error("Missing portable reference library");
    for (const auto &file : references.entryList({"*.md", "*.tsv"}, QDir::Files, QDir::Name)) {
        if (refFolder == "docs" && file == "releases.md")
            continue;
        const auto path = "reference/" + file;
        auto lines = QString::fromUtf8(agentFileBytes(agentPackageFile(root, path))).split('\n');
        for (int i = 0; i < lines.size(); ++i) {
            const auto first = i;
            QString passage = lines.at(i).trimmed();
            if (passage.isEmpty())
                continue;
            if (file.endsWith(".md") && !passage.startsWith('|') && !passage.startsWith('#'))
                while (i + 1 < lines.size() && !lines.at(i + 1).trimmed().isEmpty() &&
                       !lines.at(i + 1).startsWith('|') && !lines.at(i + 1).startsWith('#'))
                    passage += " " + lines.at(++i).trimmed();
            if (!std::all_of(terms.cbegin(), terms.cend(), [&](const auto &term) {
                    return passage.contains(term, Qt::CaseInsensitive);
                }))
                continue;
            QJsonObject hit{{"path", path}, {"line", first + 1}, {"text", passage}};
            if (file.endsWith(".tsv") && first)
                hit["symbol"] = passage.section('\t', 0, 0);
            result.append(hit);
        }
    }
    return result;
}

QJsonValue sources(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    const auto &root = ctx.library;
    const auto op = o["op"].toString();
    const auto query = o["query"].toString();
    QJsonArray result;
    if (op == "find" && (!o.contains("path") || o["path"].toString().trimmed().isEmpty())) {
        const auto term = agentReqStr(o, "query");
        const QString scope = o.value("scope").toString("sources").trimmed().toLower();
        if (!QStringList{"all", "sources", "c", "asm", "reference"}.contains(scope))
            throw Error("find scope must be all, sources, c, asm, or reference");
        const int limit = o.contains("limit")  ? agentBoundedInt(o["limit"], "limit", 1, 500)
                          : o.contains("page") ? std::numeric_limits<int>::max()
                                               : 50;
        auto makeFindHit = [&](const QString &logicalPath, int lineNum, const QString &rawLine) {
            constexpr qsizetype maxExcerpt = 320;
            QString text = rawLine;
            bool truncated = false;
            if (text.size() > maxExcerpt) {
                const qsizetype hitPos = text.indexOf(term, 0, Qt::CaseInsensitive);
                qsizetype start = 0;
                if (hitPos > maxExcerpt / 3)
                    start = std::min(hitPos - maxExcerpt / 3, text.size() - maxExcerpt);
                const bool leftCut = start > 0;
                const bool rightCut = start + maxExcerpt < text.size();
                text = (leftCut ? QString("...") : QString()) + text.mid(start, maxExcerpt) +
                       (rightCut ? QString("...") : QString());
                truncated = true;
            }
            QJsonObject hit{{"path", logicalPath}, {"line", lineNum}, {"text", text}};
            if (truncated)
                hit["truncated"] = true;
            return hit;
        };
        auto searchLines = [&](const QString &logicalPath, const QString &text) {
            const auto lines = text.split('\n');
            for (int i = 0; i < lines.size() && result.size() < limit; ++i) {
                if (lines[i].contains(term, Qt::CaseInsensitive))
                    result.append(makeFindHit(logicalPath, i + 1, lines[i]));
            }
        };
        if (scope == "all" || scope == "sources" || scope == "c") {
            QDirIterator it(root.filePath("game"), QDir::Files, QDirIterator::Subdirectories);
            while (it.hasNext() && result.size() < limit) {
                const QString abs = it.next();
                const QString rel = root.relativeFilePath(abs);
                if (scope == "c" && !rel.endsWith(".c") && !rel.endsWith(".h"))
                    continue;
                const auto data = agentFileBytes(abs);
                if (data.contains('\0'))
                    continue;
                searchLines(rel, QString::fromUtf8(data));
            }
        }
        if ((scope == "all" || scope == "reference") && result.size() < limit) {
            const QString refFolder =
                QFileInfo::exists(root.filePath("reference")) ? "reference" : "docs";
            for (const auto &file :
                 QDir(root.filePath(refFolder)).entryList(QDir::Files, QDir::Name)) {
                if (result.size() >= limit)
                    break;
                if (file == "search-corpus.json" || (refFolder == "docs" && file == "releases.md"))
                    continue;
                const QString logical = "reference/" + file;
                const auto data = agentFileBytes(agentPackageFile(root, logical));
                if (data.contains('\0'))
                    continue;
                searchLines(logical, QString::fromUtf8(data));
            }
        }
        if ((scope == "all" || scope == "asm") && result.size() < limit &&
            p.runtimeRom().revision() == 0) {
            const auto symIdx = AgentSymbolIndex::load(root);
            const auto &indexDoc = symIdx->romIndexDoc();
            const auto placementsArr = indexDoc["placements"].toArray();
            for (const auto &rv : indexDoc["regions"].toArray()) {
                if (result.size() >= limit)
                    break;
                const auto r = rv.toObject();
                const QString asmPath = r["assembly"].toString();
                if (asmPath.isEmpty() || r["kind"].toString() != "code" ||
                    !r["processor"].toString().isEmpty())
                    continue;
                const auto mappings = regionPlacements(r, placementsArr);
                const QString asmText =
                    regionAssembly(p.runtimeRom(), r, mappings, false, symIdx.get());
                searchLines(asmPath, asmText);
            }
        }
        return result;
    }
    if (op != "files") {
        QString path;
        QString sourceKind;
        const bool bySymbol = o.contains("symbol") && !o["symbol"].toString().trimmed().isEmpty();
        if (bySymbol) {
            if (o.contains("path") && !o["path"].toString().trimmed().isEmpty())
                throw Error("read accepts either path or symbol, not both");
            const QString sym = o["symbol"].toString().trimmed();
            const auto symIdx = AgentSymbolIndex::load(root);
            if (const auto *target = symIdx->findTarget(sym)) {
                path = symIdx->owners()[target->ownerIndex].toObject()["source"].toString();
                sourceKind = "c";
            } else {
                for (int rIdx : symIdx->findRegionsByName(sym)) {
                    const auto &reg = symIdx->regions()[rIdx];
                    if (!reg.assembly.isEmpty()) {
                        path = reg.assembly;
                        sourceKind = "asm";
                        break;
                    }
                }
            }
            if (path.isEmpty())
                throw Error("No readable C source or assembly region for symbol: " + sym);
        } else {
            path = agentReqStr(o, "path");
        }
        QString content;
        if (path.startsWith("asm/original/rev0/", Qt::CaseInsensitive)) {
            const auto regObj = regionQuery(p, root, {{"op", "region"}, {"name", path}}).toObject();
            path = regObj["assembly"].toString(path);
            content = regObj["source"].toString();
            if (sourceKind.isEmpty())
                sourceKind = "asm";
        } else {
            const auto data = agentFileBytes(agentPackageFile(root, path));
            content = QString::fromUtf8(data);
            if (data.contains('\0') || content.toUtf8() != data) {
                if (op == "find" || o.contains("line") || o.contains("count") ||
                    o.contains("startLine") || o.contains("endLine"))
                    throw Error("Text search and line ranges require a text file");
                return agentBinaryJson(data);
            }
            if (sourceKind.isEmpty())
                sourceKind = path.endsWith(".c") || path.endsWith(".h") ? "c" : "text";
        }
        if (op == "find") {
            const auto term = agentReqStr(o, "query");
            const int limit = o.contains("limit")  ? agentBoundedInt(o["limit"], "limit", 1, 500)
                              : o.contains("page") ? std::numeric_limits<int>::max()
                                                   : 500;
            const auto lines = content.split('\n');
            for (int i = 0; i < lines.size() && result.size() < limit; ++i) {
                if (!lines[i].contains(term, Qt::CaseInsensitive))
                    continue;
                constexpr qsizetype maxExcerpt = 320;
                QString text = lines[i];
                bool truncated = false;
                if (text.size() > maxExcerpt) {
                    const qsizetype hitPos = text.indexOf(term, 0, Qt::CaseInsensitive);
                    qsizetype start = 0;
                    if (hitPos > maxExcerpt / 3)
                        start = std::min(hitPos - maxExcerpt / 3, text.size() - maxExcerpt);
                    text = (start > 0 ? QString("...") : QString()) + text.mid(start, maxExcerpt) +
                           (start + maxExcerpt < text.size() ? QString("...") : QString());
                    truncated = true;
                }
                QJsonObject hit{{"path", path}, {"line", i + 1}, {"text", text}};
                if (truncated)
                    hit["truncated"] = true;
                result.append(hit);
            }
            return result;
        }
        const bool hasRange = o.contains("line") || o.contains("count") ||
                              o.contains("startLine") || o.contains("endLine");
        if (!hasRange && !bySymbol)
            return content;
        const auto lines = content.split('\n');
        const int maxLine = std::max(1, int(lines.size()));
        const int line = o.contains("line") ? agentBoundedInt(o["line"], "line", 1, maxLine)
                         : o.contains("startLine")
                             ? agentBoundedInt(o["startLine"], "startLine", 1, maxLine)
                             : 1;
        int count = int(lines.size()) - line + 1;
        if (o.contains("count"))
            count = agentBoundedInt(o["count"], "count", 1, 4096);
        else if (o.contains("endLine")) {
            const int endL =
                std::min(maxLine, agentBoundedInt(o["endLine"], "endLine", line, 10000000));
            count = std::min(4096, endL - line + 1);
        } else if (hasRange) {
            count = 40;
        }
        QJsonObject readOut{{"path", path},
                            {"resolvedPath", path},
                            {"sourceKind", sourceKind},
                            {"line", line},
                            {"totalLines", lines.size()},
                            {"text", lines.mid(line - 1, count).join('\n')}};
        if (bySymbol)
            readOut["symbol"] = o["symbol"].toString().trimmed();
        return readOut;
    }
    for (const auto folder : {QString("game"), QString("reference")}) {
        if (folder == "reference" && !QFileInfo::exists(root.filePath("reference")) &&
            QFileInfo::exists(root.filePath("docs"))) {
            for (const auto &file :
                 QDir(root.filePath("docs")).entryList(QDir::Files, QDir::Name)) {
                if (file == "releases.md")
                    continue;
                const QString name = "reference/" + file;
                if (!name.contains(query, Qt::CaseInsensitive))
                    continue;
                if (o.contains("content") &&
                    !QString::fromUtf8(agentFileBytes(agentPackageFile(root, name)))
                         .contains(agentReqStr(o, "content"), Qt::CaseInsensitive))
                    continue;
                result.append(name);
            }
            continue;
        }
        QDirIterator it(root.filePath(folder), QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const auto name = root.relativeFilePath(it.next());
            if (name == "reference/search-corpus.json" || name.endsWith("/search-corpus.json"))
                continue;
            if (!name.contains(query, Qt::CaseInsensitive))
                continue;
            if (o.contains("content") &&
                !QString::fromUtf8(agentFileBytes(agentPackageFile(root, name)))
                     .contains(agentReqStr(o, "content"), Qt::CaseInsensitive))
                continue;
            result.append(name);
        }
    }
    if (p.runtimeRom().revision() == 0 && !o.contains("content")) {
        const auto symIdx = AgentSymbolIndex::load(root);
        for (const auto &reg : symIdx->regions()) {
            if (reg.assembly.isEmpty())
                continue;
            if (!reg.assembly.contains(query, Qt::CaseInsensitive) &&
                !reg.name.contains(query, Qt::CaseInsensitive))
                continue;
            result.append(reg.assembly);
        }
    }
    return result;
}

QJsonValue owners(AgentExecutionContext &ctx, const QJsonObject &o) {
    const auto index = AgentSymbolIndex::load(ctx.library);
    const auto query = o["query"].toString().trimmed();
    QJsonArray result;
    for (const auto &v : index->owners()) {
        auto owner = v.toObject();
        const auto target = agent_targets::resolve(owner, query);
        if (target.isEmpty() &&
            !agent_targets::searchText(owner).contains(query, Qt::CaseInsensitive))
            continue;
        const auto aliases = QJsonArray::fromStringList(agent_targets::aliases(owner, target));
        owner["aliases"] = aliases;
        owner["excluded"] = owner.contains("excludedIndex");
        owner["compiler"] = owner.value("compilerProfile");
        if (!target.isEmpty()) {
            owner["matchedTarget"] =
                QJsonObject{{"name", target},
                            {"aliases", aliases},
                            {"ranges", owner["targetRanges"].toObject()[target]}};
            result.prepend(owner);
        } else {
            result.append(owner);
        }
    }
    return result;
}
} // namespace

void registerCodeOperations(AgentRegistry &registry) {
    using namespace agent_schema;
    registry.add(
        "lookup", lookup, readOnly, arrayPage,
        "query words; search shipped reference passages and the per-function intake table",
        {{"query", text()}}, {"query"}, list(object()), {{"query", "promotion requirements"}},
        "All query words must occur in the same shipped reference passage. search offers ranked "
        "cross-library discovery.");

    registry.add(
        "files", sources, readOnly, arrayPage,
        "optional query substring in packaged game sources, metadata, reference docs and rev0 "
        "asm",
        {{"query", text()}, {"content", text()}}, {}, list(text()), {{"query", "reference/"}},
        "Lists packaged game C/JSON files, reference docs, and US Rev 0 virtual asm/original/rev0/* "
        "regions.");
    registry.add(
        "read", sources, readOnly, noPage,
        "path or symbol; optional line/count or startLine/endLine",
        {{"path", text()},
         {"symbol", text()},
         {"line", QJsonObject{{"type", "integer"}, {"minimum", 1}, {"default", 1}}},
         {"count",
          QJsonObject{{"type", "integer"}, {"minimum", 1}, {"maximum", 4096}, {"default", 40}}},
         {"startLine", QJsonObject{{"type", "integer"}, {"minimum", 1}}},
         {"endLine", QJsonObject{{"type", "integer"}, {"minimum", 1}}}},
        {},
        either({text(), binary(),
                shape({{"path", text()},
                       {"resolvedPath", text()},
                       {"sourceKind", text()},
                       {"symbol", text()},
                       {"line", number()},
                       {"totalLines", number()},
                       {"text", text()}},
                      {"path", "line", "totalLines", "text"})}),
        {{"symbol", "battle_count_legion_support_soldiers"}},
        "Pass path or symbol (preferring accepted C source in rom-owners.json, else disassembled "
        "asm/original/rev0/*). Bare path reads return a JSON string; symbol or line/startLine/endLine/count reads return an object {path, line, totalLines, text}. endLine clamps to EOF.");
    registry.add(
        "find", sources, readOnly, arrayPage,
        "literal query across path or scope (all, sources, c, asm, reference)",
        {{"path", text()},
         {"query", text()},
         {"scope", options({"all", "sources", "c", "asm", "reference"})},
         {"limit", QJsonObject{{"type", "integer"}, {"minimum", 1}, {"maximum", 500}}}},
        {"query"},
        list(shape({{"path", text()}, {"line", number()}, {"text", text()}}, {"line", "text"})),
        {{"query", "0x82e"}, {"scope", "c"}});
    registry.add("owners", owners, readOnly, arrayPage,
                 "optional query for a function name, path or linked symbol", {{"query", text()}},
                 {}, list(object()), {{"query", "func_000424bc"}});
    registry.add("regions", region, readOnly, arrayPage,
                 "optional query, kind or containing offset across US Rev 0",
                 {{"query", text()}, {"kind", text()}, {"offset", intOrHex()}}, {}, list(object()),
                 {});
    registry.add(
        "region", region, readOnly, noPage,
        "name, assembly path or containing offset; returns placements and annotated "
        "instructions",
        {{"name", text()}, {"query", text()}, {"kind", text()}, {"offset", intOrHex()}}, {},
        object(), {{"name", "func_00219470"}},
        "Pass name (symbol or asm/original/rev0/* path, case-insensitive) or containing offset.");

    registry.add(
        "assembly", assembly, readOnly, arrayPage,
        "symbol, or offset (+ optional size/count and optional RAM address); returns annotated "
        "instructions",
        {{"symbol", text()},
         {"placement", text()},
         {"offset", intOrHex()},
         {"size", intOrHex()},
         {"count", QJsonObject{{"type", "integer"}, {"minimum", 1}, {"maximum", 4096}}},
         {"address", intOrHex()}},
        {},
        list(shape({{"offset", number()},
                    {"address", number()},
                    {"word", number()},
                    {"instruction", text()},
                    {"comment", text()},
                    {"access", text()},
                    {"targetAddress", number()},
                    {"targetSymbol", text()},
                    {"effectiveAddress", number()},
                    {"effectiveSymbol", text()}},
                   {"offset", "address", "word", "instruction"})),
        {{"symbol", "battle_set_result_phase"}, {"count", 16}},
        "Pass symbol for all member code ranges, or offset for a byte window. Use placement "
        "to select an overlay. An explicit size or count starts at the first instruction.");
}
} // namespace lordly
