#include "app/agent_knowledge.h"
#include "app/agent_knowledge_metadata.h"
#include "app/agent_operations.h"
#include "app/agent_schema.h"
#include "app/agent_targets.h"
#include "engine/rom.h"
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QMutex>
#include <QMutexLocker>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#include <memory>

namespace lordly {
namespace {
using namespace agent_knowledge;

QStringList tokens(const QString &text) {
    QStringList out;
    QString cur;
    bool prevLower = false;
    for (const QChar ch : text) {
        const ushort u = ch.unicode();
        const bool isLower = (u >= 'a' && u <= 'z');
        const bool isUpper = (u >= 'A' && u <= 'Z');
        const bool isDigit = (u >= '0' && u <= '9');
        if (isLower || isUpper || isDigit) {
            if (isUpper && prevLower && !cur.isEmpty()) {
                out.append(cur);
                cur.clear();
            }
            cur.append(isUpper ? QChar(u + 32) : ch);
            prevLower = isLower;
        } else {
            if (!cur.isEmpty()) {
                out.append(cur);
                cur.clear();
            }
            prevLower = false;
        }
    }
    if (!cur.isEmpty())
        out.append(cur);
    return out;
}
// Vocabulary expansions are navigation aids, never asserted aliases or native facts.
QStringList expand(const QStringList &terms) {
    static const QList<QStringList> groups{
        {"midnight", "clock", "calendar", "date", "day", "night", "time"},
        {"goth", "money", "currency", "funds"},
        {"squad", "unit", "roster", "army"},
        {"shop", "shopping", "purchase", "price", "cost"},
        {"spell", "magic"}, {"consumable", "item", "effect"},
        {"story", "event", "cutscene", "scene", "dialogue"},
        {"promotion", "requirements", "class", "change", "evolution"},
        {"struck", "hit", "hurt", "recoil", "flinch", "damaged", "motion", "pose", "animation"},
        {"accuracy", "evasion", "dodge", "sidestep", "parry", "block", "guard"},
        {"stronghold", "town", "morale", "liberate", "capture"},
        {"alignment", "lawful", "chaotic", "ali", "chaos"}};
    QStringList result;
    for (const auto &group : groups)
        if (std::any_of(terms.begin(), terms.end(), [&](const auto &t) { return group.contains(t); }))
            for (const auto &word : group)
                if (!terms.contains(word) && !result.contains(word))
                    result.append(word);
    return result;
}
struct Hit {
    int score = 0;
    int direct = 0;
    QJsonObject value;
};
QString sourceLayer(const QJsonObject &row) {
    if (row.contains("layer"))
        return row["layer"].toString();
    const auto path = row["path"].toString();
    const auto kind = row["kind"].toString();
    if (path.startsWith("game/") || kind == "owner" || kind == "alias" || kind == "region")
        return "game";
    const auto file = QFileInfo(path).fileName();
    if (file.startsWith("agent-") || file.startsWith("agent_") || file == "cli.cpp")
        return "agent";
    return path.startsWith("reference/editor/") ? "editor" : "reference";
}
QString sourceRole(const QJsonObject &row, const QString &layer) {
    if (row.contains("sourceRole"))
        return row["sourceRole"].toString();
    const auto path = row["path"].toString();
    if (path.startsWith("reference/mechanics-") && path.endsWith(".md"))
        return "Player's Companion game mechanics";
    if (row["kind"] == "owner" || path.startsWith("game/accepted/library/"))
        return "accepted game source";
    if (row["kind"] == "region")
        return "physical game range";
    if (row["kind"] == "alias")
        return "editor game adaptation binding";
    if (layer == "game")
        return path.endsWith(".json") ? "game metadata" : "editor game adaptation source";
    if (layer == "agent")
        return "agent tooling, instructions or example";
    return layer == "editor" ? "PC editor implementation" : "game and feature documentation";
}

struct IndexedDocFile {
    QString path;
    QString rowKind;
    QString layer;
    bool reference = false;
    bool isJson = false;
    QString content;
    QString lowerText;
};
struct KnowledgeCorpus {
    std::shared_ptr<const AgentOwnership> ownership;
    QJsonArray regions;
    QStringList regionSearchTexts;
    QJsonArray aliasRows;
    QStringList aliasSearchTexts;
    QJsonArray decompGroups;
    bool hasDecompInterest = false;
    QVector<IndexedDocFile> textFiles;

    static std::shared_ptr<const KnowledgeCorpus> load(const QDir &root) {
        const auto cacheKey = AgentOwnership::cacheKey(root);
        static QMutex mutex;
        static QHash<QString, std::shared_ptr<const KnowledgeCorpus>> cache;
        {
            QMutexLocker lock(&mutex);
            if (auto found = cache.value(cacheKey))
                return found;
        }
        auto corpus = std::make_shared<KnowledgeCorpus>();
        corpus->ownership = AgentOwnership::load(root, AgentOwnership::Search);
        corpus->regions = corpus->ownership->index["regions"].toArray();
        corpus->regionSearchTexts.reserve(corpus->regions.size());
        for (const auto &v : corpus->regions) {
            const auto reg = v.toObject();
            corpus->regionSearchTexts.append(
                (reg["name"].toString() + ' ' + reg["assembly"].toString()).toLower());
        }
        QString prebuiltAbsPath;
        if (QFileInfo::exists(root.filePath("reference/search-corpus.json"))) {
            prebuiltAbsPath = root.filePath("reference/search-corpus.json");
        } else {
            const QString binCorpus =
                QDir(QCoreApplication::applicationDirPath()).filePath("search-corpus.json");
            if (QFileInfo::exists(binCorpus) && QFileInfo::exists(root.filePath("docs")))
                prebuiltAbsPath = binCorpus;
        }
        if (!prebuiltAbsPath.isEmpty()) {
            QFile pf(prebuiltAbsPath);
            if (!pf.open(QIODevice::ReadOnly))
                throw Error("Cannot read search corpus: " + prebuiltAbsPath);
            QJsonParseError perr;
            const auto prebuiltDoc = QJsonDocument::fromJson(pf.readAll(), &perr);
            if (perr.error != QJsonParseError::NoError || !prebuiltDoc.isObject())
                throw Error("Invalid search corpus: " + prebuiltAbsPath);
            const auto prebuilt = prebuiltDoc.object();
            const bool hasPrebuiltAliases =
                prebuilt["version"].toInt() >= 2 && prebuilt["aliases"].isArray();
            if (hasPrebuiltAliases)
                corpus->aliasRows = prebuilt["aliases"].toArray();
            const auto files = prebuilt["files"].toArray();
            corpus->textFiles.reserve(files.size());
            for (const auto &fv : files) {
                const auto fobj = fv.toObject();
                const QString path = fobj["path"].toString();
                if (path.isEmpty() || (path.startsWith("game/accepted/") && path.endsWith(".json")))
                    continue;
                QString content = fobj["content"].toString();
                if (!hasPrebuiltAliases && path.startsWith("game/") && path.endsWith(".json") &&
                    (content.contains("\"symbols\"") || content.contains("\"bindings\""))) {
                    QJsonParseError err;
                    const auto doc = QJsonDocument::fromJson(content.toUtf8(), &err);
                    if (err.error != QJsonParseError::NoError)
                        throw Error("Invalid knowledge metadata: " + path);
                    aliases(doc.isArray() ? QJsonValue(doc.array()) : QJsonValue(doc.object()),
                            path, {}, corpus->aliasRows);
                }
                IndexedDocFile doc;
                doc.path = path;
                doc.reference = path.startsWith("reference/") &&
                                (path.endsWith(".md") || path.endsWith(".tsv"));
                doc.rowKind =
                    doc.reference ? QStringLiteral("reference") : QStringLiteral("source");
                doc.layer = sourceLayer(QJsonObject{{"kind", doc.rowKind}, {"path", path}});
                doc.isJson = path.endsWith(".json");
                doc.lowerText = content.toLower();
                doc.content = std::move(content);
                corpus->textFiles.append(std::move(doc));
            }
        } else {
            const auto gameFiles = packageFiles(root, "game");
            corpus->aliasRows = moduleAliases(root, gameFiles);
            const auto allFiles = gameFiles + packageFiles(root, "reference");
            corpus->textFiles.reserve(allFiles.size());
            for (const auto &path : allFiles) {
                if (path.startsWith("game/accepted/") && path.endsWith(".json"))
                    continue;
                IndexedDocFile doc;
                doc.path = path;
                doc.reference = path.startsWith("reference/") &&
                                (path.endsWith(".md") || path.endsWith(".tsv"));
                doc.rowKind =
                    doc.reference ? QStringLiteral("reference") : QStringLiteral("source");
                doc.layer = sourceLayer(QJsonObject{{"kind", doc.rowKind}, {"path", path}});
                doc.isJson = path.endsWith(".json");
                QString content = QString::fromUtf8(read(root, path));
                doc.lowerText = content.toLower();
                doc.content = std::move(content);
                corpus->textFiles.append(std::move(doc));
            }
        }
        corpus->aliasSearchTexts.reserve(corpus->aliasRows.size());
        for (const auto &v : corpus->aliasRows) {
            const auto row = v.toObject();
            corpus->aliasSearchTexts.append(
                (row["name"].toString() + ' ' + row["path"].toString()).toLower());
        }
        if (QFileInfo::exists(root.filePath("game/decomp-interest.json"))) {
            corpus->hasDecompInterest = true;
            corpus->decompGroups = json(root, "game/decomp-interest.json")["groups"].toArray();
        }
        {
            QMutexLocker lock(&mutex);
            if (cache.size() >= 4)
                cache.clear();
            cache.insert(cacheKey, corpus);
        }
        return corpus;
    }
};

QJsonValue search(AgentExecutionContext &ctx, const QJsonObject &o) {
    return searchAgentKnowledge(ctx.library, o);
}
} // namespace

QJsonObject searchAgentKnowledge(const QDir &root, const QJsonObject &request) {
    using namespace agent_knowledge;
    const auto query = request["query"].toString().trimmed();
    const bool byAddress = request.contains("address");
    const auto space = request["space"].toString();
    if (query.isEmpty() && !byAddress)
        throw Error("search requires query or address with space rom/ram");
    if (!query.isEmpty() && byAddress)
        throw Error("search accepts query or address, not both");
    if (query.size() > 200)
        throw Error("search query is limited to 200 characters");
    if (byAddress && space != "rom" && space != "ram")
        throw Error("search address requires space rom or ram");
    const auto address = byAddress ? qint64(agentUInt32(request["address"], "address")) : -1;
    const qint64 start = request.contains("start") ? agentUInt32(request["start"], "start") : 0;
    const qint64 limit = request.contains("limit") ? agentUInt32(request["limit"], "limit") : 20;
    if (limit < 1 || limit > 100)
        throw Error("search limit must be between 1 and 100");
    const auto kind = request["kind"].toString();
    if (!kind.isEmpty() && !QStringList{"owner", "alias", "region", "reference", "source"}.contains(kind))
        throw Error("search kind must be owner, alias, region, reference or source");
    const auto layerFilter = request["layer"].toString();
    if (!layerFilter.isEmpty() && !QStringList{"game", "editor", "reference", "agent"}.contains(layerFilter))
        throw Error("search layer must be game, editor, reference or agent");
    const auto corpus = KnowledgeCorpus::load(root);
    const auto &catalog = corpus->ownership->catalog;
    const auto &index = corpus->ownership->index;
    const auto &owners = corpus->ownership->owners;
    const auto &aliasRows = corpus->aliasRows;
    auto terms = tokens(query);
    static const QSet<QString> stop{"the", "a", "an", "and", "or", "to", "of", "for", "in", "on", "with"};
    terms.removeIf([&](const auto &t) { return stop.contains(t); });
    terms.removeDuplicates();
    if (!byAddress && terms.isEmpty())
        throw Error("search query requires a word, symbol or identifier");
    const auto expansions = expand(terms);
    const QString queryLower = query.toLower();
    QStringList allNeedles{queryLower};
    for (const auto &t : terms)
        if (!allNeedles.contains(t))
            allNeedles.append(t);
    for (const auto &t : expansions)
        if (!allNeedles.contains(t))
            allNeedles.append(t);
    auto hasAnyNeedle = [&](const QString &lowerHaystack) {
        for (const auto &n : allNeedles)
            if (!n.isEmpty() && lowerHaystack.contains(n))
                return true;
        return false;
    };
    QList<Hit> hits;
    const auto add = [&](QJsonObject row, QString text, bool addressMatch = false) {
        if (!kind.isEmpty() && row["kind"] != kind)
            return;
        const auto layer = sourceLayer(row);
        if (!layerFilter.isEmpty() && layerFilter != layer)
            return;
        row["layer"] = layer;
        row["sourceRole"] = sourceRole(row, layer);
        Hit hit;
        hit.value = row;
        if (byAddress) {
            if (!addressMatch)
                return;
            hit.score = 100;
        } else {
            const auto originalText = text;
            text = text.toLower();
            const bool exact = text.contains(query.toLower());
            if (!exact &&
                std::none_of(terms.begin(), terms.end(), [&](const auto &t) { return text.contains(t); }) &&
                std::none_of(expansions.begin(), expansions.end(), [&](const auto &t) { return text.contains(t); }))
                return;
            const auto words = tokens(originalText);
            QJsonArray direct, expanded;
            // Treat native identifiers such as shop_price like the same words in prose.
            const bool identifierPhrase = terms.size() > 1 && words.join(' ').contains(terms.join(' '));
            for (const auto &term : terms)
                if (words.contains(term) || text.contains(term + '_'))
                    direct.append(term);
            QJsonArray contextTerms;
            if (row["kind"] == "source" && layer == "game" && !direct.isEmpty()) {
                const auto pathWords = tokens(row["path"].toString());
                for (const auto &term : terms)
                    if (!direct.contains(term) && pathWords.contains(term)) {
                        direct.append(term);
                        contextTerms.append(term);
                    }
            }
            for (const auto &term : expansions)
                if (words.contains(term))
                    expanded.append(term);
            hit.direct = direct.size();
            if (!exact && direct.isEmpty() && expanded.isEmpty())
                return;
            hit.score = (exact || identifierPhrase ? 100 : 0) + direct.size() * 15 + std::min(expanded.size(), qsizetype(4)) * 3;
            if (direct.size() == terms.size())
                hit.score += 50;
            if (row["kind"] == "alias" || row["kind"] == "owner")
                hit.score += 5;
            if (row["name"].toString().compare(query, Qt::CaseInsensitive) == 0)
                hit.score += 100;
            // A literal phrase in a GUI label or the CLI's own example must not bury
            // an equally relevant native identifier. Explicit layer filters remain available.
            if (layer == "game") {
                if (direct.isEmpty())
                    hit.score += row["kind"] == "owner" ? 0 : 15;
                else
                    hit.score += row["sourceRole"] == "game metadata" ? 15 : 45;
            }
            else if (layer == "reference") {
                const bool mechanics = row["sourceRole"] == "Player's Companion game mechanics";
                if (mechanics) {
                    hit.score += 25;
                    const auto slug =
                        QFileInfo(row["path"].toString()).completeBaseName().mid(10);
                    if (!slug.isEmpty() && tokens(slug) == terms && originalText.startsWith("# "))
                        hit.score += 120;
                }
                // A section devoted to a term is a better reading entry point
                // than an incidental use of that term in an equipment table.
                if (originalText.startsWith('#') && !direct.isEmpty()) {
                    auto heading = originalText.sliced(originalText.indexOf(u' ') + 1).trimmed();
                    if (heading.compare(query, Qt::CaseInsensitive) == 0)
                        hit.score += 80;
                    else if (exact || identifierPhrase)
                        hit.score += 40;
                }
            }
            else if (layer == "editor")
                hit.score -= 100;
            else if (layer == "agent")
                hit.score -= 300;
            // A minified data file can put unrelated concepts on one enormous line.
            // Retain it as a navigation lead without treating file-wide co-occurrence
            // as a focused native explanation.
            if (row["textScope"] == "long data line")
                hit.score -= 50;
            hit.value["matchedTerms"] = direct;
            if (!contextTerms.isEmpty())
                hit.value["pathContextTerms"] = contextTerms;
            hit.value["expandedTerms"] = expanded;
            hit.value["match"] = exact ? "literal" : direct.isEmpty() ? "vocabulary lead" : "terms";
        }
        hit.value["score"] = hit.score;
        hits.append(hit);
    };
    const auto &ownership = *corpus->ownership;
    QMap<int, AgentOwnership::Part> addressMatches;
    if (byAddress)
        addressMatches = ownership.partsAt(address, space);
    for (int i = 0; i < owners.size(); ++i) {
        if (byAddress ? !addressMatches.contains(i) : !hasAnyNeedle(ownership.searchTexts[i]))
            continue;
        const auto owner = owners[i].toObject();
        const auto before = hits.size();
        const auto target = agent_targets::resolve(owner, query);
        auto row = target.isEmpty() ? ownerRow(owner, i) : memberRow(owner, i, target);
        if (!target.isEmpty())
            row["aliases"] = QJsonArray::fromStringList(agent_targets::aliases(owner, target));
        add(row, ownership.searchTexts[i], byAddress);
        if (hits.size() != before && !query.isEmpty()) {
            QJsonArray linked;
            const auto bindings = owner["bindings"].toObject();
            for (auto binding = bindings.begin(); binding != bindings.end(); ++binding)
                if (binding.key().contains(query, Qt::CaseInsensitive))
                    linked.append(QJsonObject{{"name", binding.key()}, {"ramAddress", binding.value()},
                                               {"relation", "linker dependency, not a proven call/read/write"}});
            if (!linked.isEmpty())
                hits.last().value["matchedBindings"] = linked;
        }
    }
    for (int i = 0; i < aliasRows.size(); ++i) {
        if (!byAddress && !hasAnyNeedle(corpus->aliasSearchTexts[i]))
            continue;
        const auto row = aliasRows[i].toObject();
        add(row, row["name"].toString() + ' ' + row["path"].toString(),
            space == "ram" && row["ramAddress"].toInteger() == address);
    }
    for (int i = 0; i < corpus->regions.size(); ++i) {
        if (!byAddress && !hasAnyNeedle(corpus->regionSearchTexts[i]))
            continue;
        const auto region = corpus->regions[i].toObject();
        const auto offset = region["offset"].toInteger(), size = region["size"].toInteger();
        bool contains = space == "rom" && address >= offset && address < offset + size;
        if (space == "ram")
            for (const auto &p : placements(index, offset, size)) {
                const auto at = p.toObject()["ramAddress"].toInteger();
                contains |= address >= at && address < at + size;
            }
        // Avoid computing every region's placement list for ordinary text searches.
        QJsonObject row{{"kind", "region"}};
        const auto before = hits.size();
        add(row, region["name"].toString() + ' ' + region["assembly"].toString(), contains);
        if (hits.size() != before) {
            auto full = regionRow(region, index);
            const auto match = hits.last().value;
            for (auto it = match.begin(); it != match.end(); ++it)
                full[it.key()] = it.value();
            hits.last().value = full;
        }
    }
    if (!byAddress && (kind.isEmpty() || kind == "reference") &&
        (layerFilter.isEmpty() || layerFilter == "game") && corpus->hasDecompInterest) {
        const auto &groups = corpus->decompGroups;
        for (int i = 0; i < groups.size(); ++i) {
            const auto group = groups[i].toObject();
            QJsonArray next{QJsonObject{{"op", "read"}, {"path", "game/decomp-interest.json"},
                                        {"line", 1}, {"count", 40}}};
            for (const auto &symbol : group["symbols"].toArray()) {
                if (next.size() >= 7)
                    break;
                next.append(QJsonObject{{"op", "symbol"}, {"name", symbol}});
            }
            const auto text = group["behavior"].toString() + " " + group["benefit"].toString();
            add(QJsonObject{{"kind", "reference"}, {"layer", "game"},
                            {"sourceRole", "gameplay consumer index"}, {"name", group["id"]},
                            {"path", "game/decomp-interest.json"}, {"text", text.left(500)},
                            {"symbols", group["symbols"]}, {"editorUse", group["editorUse"]},
                            {"status", "Curated consumer-map leads; verify each symbol's precise behavior and matching status."},
                            {"qualification", group["preserve"]},
                            {"evidence", evidence("game/decomp-interest.json", "shipped consumer map", 0,
                                                    "/groups/" + QString::number(i))}, {"next", next}}, text);
        }
    }
    int scannedFiles = 0;
    if (!byAddress && (kind.isEmpty() || kind == "reference" || kind == "source")) {
        for (const auto &doc : corpus->textFiles) {
            if (!kind.isEmpty() && kind != doc.rowKind)
                continue;
            if (!layerFilter.isEmpty() && layerFilter != doc.layer)
                continue;
            ++scannedFiles;
            if (!hasAnyNeedle(doc.lowerText))
                continue;
            const auto &path = doc.path;
            const auto &rowKind = doc.rowKind;
            const bool reference = doc.reference;
            const auto lines = doc.content.split('\n');
            for (int i = 0; i < lines.size(); ++i) {
                const auto line = lines[i].trimmed();
                if (line.isEmpty() || !hasAnyNeedle(line.toLower()))
                    continue;
                // Score before constructing evidence and navigation for every source line.
                const auto before = hits.size();
                QJsonObject candidate{{"kind", rowKind}, {"path", path}};
                if (doc.isJson && line.size() > 2000)
                    candidate["textScope"] = "long data line";
                add(candidate, line);
                if (hits.size() == before)
                    continue;
                auto at = line.indexOf(query, 0, Qt::CaseInsensitive);
                if (at < 0)
                    for (const auto &word : terms + expansions) {
                        at = line.indexOf(word, 0, Qt::CaseInsensitive);
                        if (at >= 0)
                            break;
                    }
                const auto excerptStart = std::max(qsizetype(0), at - 120);
                QJsonObject row{{"kind", rowKind}, {"path", path}, {"line", i + 1},
                                {"text", line.mid(excerptStart, 500)},
                                {"excerptCharacterStart", excerptStart}, {"textTruncated", line.size() > 500},
                                {"status", reference ? "documented lead; verify against source and runtime"
                                                      : "shipped source text; inspect surrounding control flow"},
                                {"evidence", evidence(path, reference ? "documentation" : "source", i + 1)},
                                {"next", QJsonArray{QJsonObject{{"op", "read"}, {"path", path},
                                                               {"line", std::max(1, i - 4)}, {"count", 30}}}}};
                if (path.startsWith("game/")) {
                    const auto fileSymbol = QFileInfo(path).completeBaseName();
                    if (fileSymbol.startsWith("func_")) {
                        row["symbols"] = QJsonArray{fileSymbol};
                        auto navigation = row["next"].toArray();
                        navigation.append(QJsonObject{{"op", "symbol"}, {"name", fileSymbol}});
                        row["next"] = navigation;
                    }
                }
                const auto match = hits.last().value;
                for (auto it = match.begin(); it != match.end(); ++it)
                    row[it.key()] = it.value();
                hits.last().value = row;
            }
        }
    }
    std::stable_sort(hits.begin(), hits.end(), [](const Hit &a, const Hit &b) { return a.score > b.score; });
    QJsonArray result;
    for (qint64 i = start; i < hits.size() && i < start + limit; ++i) {
        auto row = hits[int(i)].value;
        if (row["kind"] == "alias")
            row["ownerCandidates"] = ownersAt(*corpus->ownership, row["ramAddress"].toInteger());
        result.append(row);
    }
    QJsonArray next;
    if (start + limit < hits.size()) {
        auto more = request;
        more["op"] = "search";
        more["start"] = start + limit;
        more["limit"] = limit;
        next.append(more);
    }
    if (hits.isEmpty()) {
        if (byAddress) {
            if (space == "rom")
                next.append(QJsonObject{{"op", "regions"}, {"offset", address},
                                        {"page", QJsonObject{{"start", 0}, {"limit", 20}}}});
            else
                next.append(QJsonObject{{"op", "read"}, {"path", "game/accepted/rom-index.json"},
                                        {"line", 1}, {"count", 50}});
        } else {
            next.append(QJsonObject{{"op", "files"}, {"content", query},
                                    {"page", QJsonObject{{"start", 0}, {"limit", 20}}}});
            next.append(QJsonObject{{"op", "search"}, {"query", terms.value(0)}, {"limit", 20}});
        }
    }
    return {{"schemaVersion", 1}, {"query", query}, {"space", space}, {"layer", layerFilter},
            {"address", byAddress ? QJsonValue(address) : QJsonValue()},
            {"total", hits.size()}, {"start", start}, {"limit", limit},
            {"hasMore", start + limit < hits.size()}, {"items", result},
            {"matchingMode", byAddress ? "containing range or exact binding" :
                                         "ranked literal, matching terms and vocabulary leads; all terms are not required"},
            {"expandedVocabulary", QJsonArray::fromStringList(expansions)},
            {"coverage", QJsonObject{{"profile", "us-rev0"}, {"revision", catalog["revision"]},
                                      {"owners", owners.size()}, {"aliases", aliasRows.size()},
                                      {"regions", index["regions"].toArray().size()},
                                      {"textFilesScanned", scannedFiles},
                                      {"source", "current packaged game/ and reference/ files"},
                                      {"missMeaning", "No indexed match; this does not prove the behavior or symbol is absent."}}},
            {"notes", notes()}, {"next", next}};
}

void registerSearchOperations(AgentRegistry &registry) {
    using namespace agent_schema;
    registry.add(
        "search", search, readOnly, noPage,
        "ranked cross-library discovery by query or address and explicit address space",
        {{"query", text()},
         {"address", intOrHex()},
         {"space", options({"rom", "ram"})},
         {"layer", options({"game", "editor", "reference", "agent"})},
         {"kind", options({"owner", "alias", "region", "reference", "source"})},
         {"start", QJsonObject{{"type", "integer"}, {"minimum", 0}, {"default", 0}}},
         {"limit",
          QJsonObject{{"type", "integer"}, {"minimum", 1}, {"maximum", 100}, {"default", 20}}}},
        {},
        shape({{"schemaVersion", number()},
               {"query", text()},
               {"space", text()},
               {"layer", text()},
               {"address", either({number(), type("null")})},
               {"total", number()},
               {"start", number()},
               {"limit", number()},
               {"hasMore", type("boolean")},
               {"items", list(object())},
               {"matchingMode", text()},
               {"expandedVocabulary", list(text())},
               {"coverage", object()},
               {"notes", list(text())},
               {"next", list(object())}},
              {"schemaVersion", "total", "items", "hasMore"}),
        {{"query", "damage"}},
        "Requires query or address (with space). Ranks dedicated mechanics chapters and native "
        "symbols ahead of incidental mentions.",
        {{"oneOf", QJsonArray{QJsonObject{{"required", QJsonArray{"query"}}},
                              QJsonObject{{"required", QJsonArray{"address"}}}}},
         {"dependentRequired", QJsonObject{{"address", QJsonArray{"space"}}}}});
}
} // namespace lordly
