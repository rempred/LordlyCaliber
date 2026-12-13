#pragma once
#include "engine/rom.h"
#include "app/agent_targets.h"
#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutex>
#include <QMutexLocker>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#include <cmath>
#include <memory>

// Package-only discovery. No ROM bytes or private research are consulted.
// {"op":"search","query":"midnight","limit":5}
// {"op":"search","address":"0x8016c5bc","space":"ram"}
namespace lordly {
namespace agent_knowledge {
inline QString hex(qint64 value) {
    return QString("0x%1").arg(value, 8, 16, QChar('0'));
}
inline QByteArray read(const QDir &root, const QString &path) {
    if (path.isEmpty() || path.contains("..") || QDir::isAbsolutePath(path))
        throw Error("Missing or out-of-package knowledge file: " + path);
    QString mapped = path;
    if (path.startsWith("reference/") && !QFileInfo::exists(root.filePath("reference")) &&
        QFileInfo::exists(root.filePath("docs")))
        mapped = "docs/" + path.mid(10);
    const QString fullPath = root.filePath(mapped);
    const QFileInfo info(fullPath);
    if (!info.exists() || !info.isFile())
        throw Error("Missing or out-of-package knowledge file: " + path);
    if (info.isSymLink()) {
        const auto canonical = info.canonicalFilePath();
        if (canonical.isEmpty() ||
            !canonical.startsWith(root.canonicalPath() + '/', Qt::CaseInsensitive))
            throw Error("Missing or out-of-package knowledge file: " + path);
    }
    QFile file(fullPath);
    if (!file.open(QIODevice::ReadOnly))
        throw Error("Cannot read knowledge file: " + path);
    return file.readAll();
}
inline QJsonObject json(const QDir &root, const QString &path) {
    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(read(root, path), &error);
    if (error.error != QJsonParseError::NoError || !document.isObject())
        throw Error("Invalid knowledge metadata: " + path);
    return document.object();
}
inline qint64 number(const QJsonValue &value, const QString &name) {
    bool ok = false;
    qint64 result = -1;
    if (value.isString()) {
        const auto text = value.toString().trimmed();
        result = text.toLongLong(&ok, text.startsWith("0x", Qt::CaseInsensitive) ? 16 : 10);
    } else if (value.isDouble()) {
        const auto n = value.toDouble();
        ok = std::isfinite(n) && n >= 0 && n <= 0xffffffffLL && std::floor(n) == n;
        if (ok)
            result = qint64(n);
    }
    if (!ok || result < 0 || result > 0xffffffffLL)
        throw Error(name + " must be an unsigned 32-bit integer or hexadecimal string");
    return result;
}
inline QJsonObject evidence(const QString &path, const QString &status, int line = 0,
                            const QString &pointer = {}) {
    QJsonObject result{{"path", path}, {"status", status}};
    if (line)
        result["line"] = line;
    if (!pointer.isEmpty())
        result["jsonPointer"] = pointer;
    return result;
}
inline QJsonArray ranges(const QJsonObject &owner) {
    QJsonArray result;
    for (const auto &v : owner["parts"].toArray()) {
        auto p = v.toObject();
        QJsonObject row{{"romOffset", p["start"]}, {"ramAddress", p["address"]},
                        {"size", p["size"]}, {"section", p["section"]}, {"code", p["code"]}};
        row["romOffsetHex"] = hex(p["start"].toInteger());
        row["ramAddressHex"] = hex(p["address"].toInteger());
        result.append(row);
    }
    return result;
}
inline QJsonObject ownerRow(const QJsonObject &owner, int index) {
    return {{"kind", "owner"}, {"name", owner["name"]}, {"targets", owner["targets"]},
            {"path", owner["source"]}, {"ranges", ranges(owner)},
            {"status", "accepted matching source; current project activation is not inferred"},
            {"evidence", evidence("game/accepted/rom-owners.json", "generated ownership metadata",
                                    0, owner.contains("excludedIndex")
                                           ? "/excludedRegions/" + QString::number(owner["excludedIndex"].toInt())
                                           : "/sources/" + QString::number(index))},
            {"next", QJsonArray{QJsonObject{{"op", "read"}, {"path", owner["source"]},
                                            {"line", 1}, {"count", 80}}}}};
}
inline QJsonObject memberRow(const QJsonObject &owner, int index, const QString &name) {
    auto row = ownerRow(owner, index);
    auto member = owner["targetRanges"].toObject()[name].toArray();
    if (member.isEmpty()) return row;
    for (qsizetype i = 0; i < member.size(); ++i) {
        auto part = member.at(i).toObject();
        part["code"] = 1;
        part["section"] = ".text";
        member[i] = part;
    }
    row["name"] = name;
    row["ranges"] = ranges(QJsonObject{{"parts", member}});
    return row;
}
inline QJsonArray ownersAt(const QJsonArray &owners, qint64 address) {
    QJsonArray result;
    for (int i = 0; i < owners.size(); ++i) {
        const auto owner = owners[i].toObject();
        for (const auto &v : owner["parts"].toArray()) {
            const auto part = v.toObject();
            const auto start = part["address"].toInteger();
            if (address < start || address >= start + part["size"].toInteger())
                continue;
            auto candidate = memberRow(owner, i, part["symbol"].toString());
            candidate["relation"] = address == start ? "same RAM entry" : "within RAM range";
            candidate["qualification"] = "Address correspondence only. Overlays can reuse RAM; "
                                         "verify the ROM range and loading context.";
            result.append(candidate);
            break;
        }
    }
    return result;
}
inline QJsonArray placements(const QJsonObject &index, qint64 offset, qint64 size) {
    QJsonArray result;
    for (const auto &v : index["placements"].toArray()) {
        const auto p = v.toObject();
        const auto start = p["start"].toInteger();
        if (offset >= start && offset + size <= p["end"].toInteger()) {
            const auto address = p["address"].toInteger() + offset - start;
            result.append(QJsonObject{{"name", p["name"]}, {"ramAddress", address},
                                      {"ramAddressHex", hex(address)}, {"romOffset", offset},
                                      {"size", size}});
        }
    }
    return result;
}
inline QJsonObject regionRow(const QJsonObject &region, const QJsonObject &index) {
    const auto offset = region["offset"].toInteger();
    return {{"kind", "region"}, {"name", region["name"]}, {"regionKind", region["kind"]},
            {"romOffset", offset}, {"romOffsetHex", hex(offset)}, {"size", region["size"]},
            {"assembly", region["assembly"]},
            {"placements", placements(index, offset, region["size"].toInteger())},
            {"status", "physical US Rev 0 source range; placements are possible loading contexts"},
            {"evidence", evidence("game/accepted/rom-index.json", "generated ROM/overlay map")},
            {"next", QJsonArray{QJsonObject{{"op", "region"}, {"name", region["name"]}}}}};
}
inline void aliases(const QJsonValue &value, const QString &path, const QString &pointer,
                    QJsonArray &result) {
    if (value.isArray()) {
        const auto array = value.toArray();
        for (int i = 0; i < array.size(); ++i)
            aliases(array[i], path, pointer + '/' + QString::number(i), result);
        return;
    }
    if (!value.isObject())
        return;
    const auto object = value.toObject();
    for (auto it = object.begin(); it != object.end(); ++it) {
        auto escaped = it.key();
        escaped.replace('~', "~0").replace('/', "~1");
        const auto at = pointer + '/' + escaped;
        if ((it.key() == "symbols" || it.key() == "bindings") && it.value().isObject()) {
            const auto bindings = it.value().toObject();
            for (auto binding = bindings.begin(); binding != bindings.end(); ++binding) {
                qint64 address = -1;
                if (binding.value().isDouble()) {
                    const double d = binding.value().toDouble(-1);
                    if (std::isfinite(d) && std::floor(d) == d)
                        address = binding.value().toInteger(-1);
                } else if (binding.value().isString()) {
                    bool ok = false;
                    const auto text = binding.value().toString().trimmed();
                    const qulonglong parsed = text.toULongLong(
                        &ok, text.startsWith("0x", Qt::CaseInsensitive) ? 16 : 10);
                    if (ok && parsed <= 0xffffffffULL)
                        address = qint64(parsed);
                }
                if (address < 0x80000000LL || address >= 0x80800000LL)
                    continue;
                auto key = binding.key();
                key.replace('~', "~0").replace('/', "~1");
                result.append(QJsonObject{
                    {"kind", "alias"}, {"name", binding.key()}, {"path", path},
                    {"ramAddress", address}, {"ramAddressHex", hex(address)},
                    {"status", "editor module binding; descriptive name is not proof of game semantics"},
                    {"evidence", evidence(path, "shipped editor adaptation metadata", 0, at + '/' + key)},
                    {"next", QJsonArray{QJsonObject{{"op", "read"}, {"path", path},
                                                    {"line", 1}, {"count", 80}}}}});
            }
        }
        aliases(it.value(), path, at, result);
    }
}
inline QStringList packageFiles(const QDir &root, const QString &folder) {
    QStringList result;
    if (folder == "reference" && !QFileInfo::exists(root.filePath("reference")) &&
        QFileInfo::exists(root.filePath("docs"))) {
        const QDir docs(root.filePath("docs"));
        for (const auto &file : docs.entryList(QDir::Files, QDir::Name)) {
            if (file == "releases.md")
                continue;
            const auto suffix = QFileInfo(file).suffix().toLower();
            if (QStringList{"md", "tsv", "json", "py"}.contains(suffix))
                result.append("reference/" + file);
        }
        return result;
    }
    QDirIterator it(root.filePath(folder), QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const auto path = root.relativeFilePath(it.next());
        if (path == "reference/search-corpus.json" || path.endsWith("/search-corpus.json"))
            continue;
        const auto suffix = QFileInfo(path).suffix().toLower();
        if (QStringList{"c", "cpp", "h", "s", "md", "tsv", "json", "py"}.contains(suffix))
            result.append(path);
    }
    std::sort(result.begin(), result.end());
    return result;
}
inline QJsonArray moduleAliases(const QDir &root, const QStringList &files) {
    QJsonArray result;
    for (const auto &path : files) {
        if (!path.endsWith(".json") || path.startsWith("game/accepted/"))
            continue;
        const auto bytes = read(root, path);
        if (!bytes.contains("\"symbols\"") && !bytes.contains("\"bindings\""))
            continue;
        QJsonParseError error;
        const auto document = QJsonDocument::fromJson(bytes, &error);
        if (error.error != QJsonParseError::NoError)
            throw Error("Invalid knowledge metadata: " + path);
        aliases(document.isArray() ? QJsonValue(document.array()) : QJsonValue(document.object()),
                path, {}, result);
    }
    return result;
}
inline QStringList tokens(const QString &text) {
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
inline QStringList expand(const QStringList &terms) {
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
inline QString sourceLayer(const QJsonObject &row) {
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
inline QString sourceRole(const QJsonObject &row, const QString &layer) {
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
inline QJsonArray notes() {
    return {"This index describes shipped source and metadata. Inspect the current project and "
            "build plan to determine which adaptation is installed.",
            "Linker bindings are dependencies, not a complete call graph or proven calls, reads or writes.",
            "RAM locations may belong to several overlays. No candidate is assumed to be currently loaded.",
            "Documentation and descriptive names are leads. Matching source proves bytes, not every "
            "semantic name or runtime predicate. Test relevant exported game paths."};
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
    QJsonObject catalog;
    QJsonObject index;
    QJsonArray owners;
    QStringList ownerSearchTexts;
    QJsonArray regions;
    QStringList regionSearchTexts;
    QJsonArray aliasRows;
    QStringList aliasSearchTexts;
    QJsonArray decompGroups;
    bool hasDecompInterest = false;
    QVector<IndexedDocFile> textFiles;

    static std::shared_ptr<const KnowledgeCorpus> load(const QDir &root) {
        const QString ownersPath = root.filePath("game/accepted/rom-owners.json");
        const QFileInfo ownersInfo(ownersPath);
        const QString cacheKey = root.canonicalPath() + '|' +
                                 QString::number(ownersInfo.size()) + '|' +
                                 QString::number(ownersInfo.lastModified().toMSecsSinceEpoch());
        static QMutex mutex;
        static QHash<QString, std::shared_ptr<const KnowledgeCorpus>> cache;
        {
            QMutexLocker lock(&mutex);
            if (auto found = cache.value(cacheKey))
                return found;
        }
        auto corpus = std::make_shared<KnowledgeCorpus>();
        corpus->catalog = json(root, "game/accepted/rom-owners.json");
        corpus->index = json(root, "game/accepted/rom-index.json");
        if (!corpus->catalog["sources"].isArray() || !corpus->index["regions"].isArray())
            throw Error("Invalid packaged ownership or ROM index");
        corpus->owners = corpus->catalog["sources"].toArray();
        corpus->ownerSearchTexts.reserve(corpus->owners.size());
        for (const auto &v : corpus->owners) {
            const auto owner = v.toObject();
            corpus->ownerSearchTexts.append(
                (owner["name"].toString() + ' ' + owner["source"].toString() + ' ' +
                 owner["bindings"].toObject().keys().join(' '))
                    .toLower());
        }
        corpus->regions = corpus->index["regions"].toArray();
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
} // namespace agent_knowledge

inline QJsonObject searchAgentKnowledge(const QDir &root, const QJsonObject &request) {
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
    const auto address = byAddress ? number(request["address"], "address") : -1;
    const auto start = request.contains("start") ? number(request["start"], "start") : 0;
    const auto limit = request.contains("limit") ? number(request["limit"], "limit") : 20;
    if (limit < 1 || limit > 100)
        throw Error("search limit must be between 1 and 100");
    const auto kind = request["kind"].toString();
    if (!kind.isEmpty() && !QStringList{"owner", "alias", "region", "reference", "source"}.contains(kind))
        throw Error("search kind must be owner, alias, region, reference or source");
    const auto layerFilter = request["layer"].toString();
    if (!layerFilter.isEmpty() && !QStringList{"game", "editor", "reference", "agent"}.contains(layerFilter))
        throw Error("search layer must be game, editor, reference or agent");
    const auto corpus = KnowledgeCorpus::load(root);
    const auto &catalog = corpus->catalog;
    const auto &index = corpus->index;
    const auto &owners = corpus->owners;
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
    for (int i = 0; i < owners.size(); ++i) {
        if (!byAddress && !hasAnyNeedle(corpus->ownerSearchTexts[i]))
            continue;
        const auto owner = owners[i].toObject();
        bool contains = false;
        if (byAddress) {
            for (const auto &v : owner["parts"].toArray()) {
                const auto part = v.toObject();
                const auto at = part[space == "ram" ? "address" : "start"].toInteger();
                contains |= address >= at && address < at + part["size"].toInteger();
            }
        }
        const auto before = hits.size();
        add(ownerRow(owner, i), owner["name"].toString() + ' ' + owner["source"].toString() + ' ' +
                                  owner["bindings"].toObject().keys().join(' '), contains);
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
            row["ownerCandidates"] = ownersAt(owners, row["ramAddress"].toInteger());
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

// Enrich existing symbol output, or resolve a descriptive adaptation alias.
// Returns bounded evidence and explicitly qualified linker references.
inline QJsonObject resolveAgentKnowledge(const QDir &root, const QString &name,
                                        const QByteArray &inputRom = {}) {
    using namespace agent_knowledge;
    if (name.trimmed().isEmpty())
        throw Error("symbol name is required");
    const auto owners = agent_targets::sources(json(root, "game/accepted/rom-owners.json"));
    const auto aliases = moduleAliases(root, packageFiles(root, "game"));
    QJsonArray matches;
    QSet<qint64> addresses;
    QSet<QString> names{name.toLower()};
    for (const auto &v : aliases) {
        auto alias = v.toObject();
        if (alias["name"].toString().compare(name, Qt::CaseInsensitive))
            continue;
        const auto address = alias["ramAddress"].toInteger();
        addresses.insert(address);
        alias["ownerCandidates"] = ownersAt(owners, address);
        matches.append(alias);
    }
    for (int i = 0; i < owners.size(); ++i) {
        const auto owner = owners[i].toObject();
        const auto target = agent_targets::resolve(owner, name);
        if (target.isEmpty()) continue;
        names.insert(target.toLower());
        auto row = memberRow(owner, i, target);
        const auto member = owner["targetRanges"].toObject()[target].toArray();
        if (!member.isEmpty()) {
            addresses.insert(member.first().toObject()["address"].toInteger());
        } else if (owner["targets"].toArray().size() == 1) {
            addresses.insert(owner["address"].toInteger());
        }
        matches.append(row);
    }
    QJsonArray references;
    int referenceTotal = 0;
    for (const auto &v : owners) {
        const auto owner = v.toObject(), bindings = owner["bindings"].toObject();
        for (auto binding = bindings.begin(); binding != bindings.end(); ++binding) {
            if (!names.contains(binding.key().toLower()) && !addresses.contains(binding.value().toInteger()))
                continue;
            ++referenceTotal;
            if (references.size() < 100)
                references.append(QJsonObject{{"kind", "linker dependency"}, {"source", owner["source"]},
                                               {"targets", owner["targets"]}, {"boundName", binding.key()},
                                               {"ramAddress", binding.value()},
                                               {"qualification", "Binding metadata does not establish a call, read or write. "
                                                                 "Address-only joins may cross overlay contexts."}});
        }
    }
    QJsonObject directCalls{{"available", !inputRom.isEmpty()}, {"limit", 100},
                             {"scope", "Direct MIPS JAL encodings in indexed US Rev 0 code ranges "
                                       "of the loaded input ROM, using each known placement."},
                             {"qualification", "An encoded call is not proof of execution or reachability. "
                                               "Shared RAM addresses can target different overlay occupants. "
                                               "JALR, indirect calls, jumps and unindexed code are not covered."}};
    if (!inputRom.isEmpty()) {
        const auto index = json(root, "game/accepted/rom-index.json");
        QJsonArray calls;
        QSet<QString> seen;
        int total = 0, unplaced = 0;
        for (const auto &v : index["regions"].toArray()) {
            const auto region = v.toObject();
            if (region["kind"] != "code" || region.contains("processor"))
                continue;
            const auto offset = region["offset"].toInteger(), size = region["size"].toInteger();
            if (offset < 0 || size < 4 || offset + size > inputRom.size() || offset % 4)
                continue;
            const auto maps = placements(index, offset, size);
            if (maps.isEmpty()) {
                ++unplaced;
                continue;
            }
            for (qint64 delta = 0; delta + 4 <= size; delta += 4) {
                const auto at = offset + delta;
                const auto bytes = reinterpret_cast<const unsigned char *>(inputRom.constData() + at);
                const quint32 word = (quint32(bytes[0]) << 24) | (quint32(bytes[1]) << 16) |
                                     (quint32(bytes[2]) << 8) | quint32(bytes[3]);
                if (word >> 26 != 3)
                    continue;
                for (const auto &m : maps) {
                    const auto map = m.toObject();
                    const auto pc = map["ramAddress"].toInteger() + delta;
                    const auto target = ((pc + 4) & 0xf0000000LL) | ((word & 0x03ffffffLL) << 2);
                    if (!addresses.contains(target))
                        continue;
                    const auto key = QString::number(at) + '/' + map["name"].toString() + '/' + QString::number(target);
                    if (seen.contains(key))
                        continue;
                    seen.insert(key);
                    ++total;
                    if (calls.size() < 100)
                        calls.append(QJsonObject{{"kind", "encoded direct call"}, {"instruction", "jal"},
                                                  {"romOffset", at}, {"romOffsetHex", hex(at)},
                                                  {"ramAddress", pc}, {"ramAddressHex", hex(pc)},
                                                  {"word", qint64(word)}, {"targetRamAddress", target},
                                                  {"targetRamAddressHex", hex(target)},
                                                  {"callerRegion", region["name"]},
                                                  {"callerAssembly", region["assembly"]},
                                                  {"callerPlacement", map["name"]},
                                                  {"callerPlacementCount", maps.size()},
                                                  {"evidence", "Instruction word read from normalized loaded input ROM; "
                                                               "caller range and placement from shipped rom-index.json"},
                                                  {"next", QJsonArray{QJsonObject{{"op", "assembly"},
                                                                                 {"offset", at}, {"size", 8},
                                                                                 {"address", pc}}}}});
                }
            }
        }
        directCalls["items"] = calls;
        directCalls["total"] = total;
        directCalls["truncated"] = total > calls.size();
        directCalls["unplacedCodeRegions"] = unplaced;
    } else {
        directCalls["reason"] = "Instruction evidence requires a US Rev 0 input ROM.";
    }
    return {{"schemaVersion", 1}, {"name", name}, {"matches", matches},
            {"references", references}, {"referenceTotal", referenceTotal},
            {"referencesTruncated", referenceTotal > references.size()}, {"directCalls", directCalls},
            {"notes", notes()},
            {"next", QJsonArray{QJsonObject{{"op", "search"}, {"query", name}, {"limit", 20}}}}};
}
} // namespace lordly
