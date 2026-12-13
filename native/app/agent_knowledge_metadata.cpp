#include "app/agent_knowledge_metadata.h"
#include "app/agent_common.h"
#include "engine/rom.h"
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <algorithm>

namespace lordly::agent_knowledge {
static QString hex(qint64 value) { return QString("0x%1").arg(value, 8, 16, QChar('0')); }
QByteArray read(const QDir &root, const QString &path) {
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
QJsonObject json(const QDir &root, const QString &path) {
    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(read(root, path), &error);
    if (error.error != QJsonParseError::NoError || !document.isObject())
        throw Error("Invalid knowledge metadata: " + path);
    return document.object();
}
QJsonObject evidence(const QString &path, const QString &status, int line, const QString &pointer) {
    QJsonObject result{{"path", path}, {"status", status}};
    if (line)
        result["line"] = line;
    if (!pointer.isEmpty())
        result["jsonPointer"] = pointer;
    return result;
}
static QJsonArray ranges(const QJsonObject &owner) {
    QJsonArray result;
    for (const auto &v : owner["parts"].toArray()) {
        auto p = v.toObject();
        QJsonObject row{{"romOffset", p["start"]},
                        {"ramAddress", p["address"]},
                        {"size", p["size"]},
                        {"section", p["section"]},
                        {"code", p["code"]}};
        row["romOffsetHex"] = hex(p["start"].toInteger());
        row["ramAddressHex"] = hex(p["address"].toInteger());
        result.append(row);
    }
    return result;
}
QJsonObject ownerRow(const QJsonObject &owner, int index) {
    return {{"kind", "owner"},
            {"name", owner["name"]},
            {"targets", owner["targets"]},
            {"path", owner["source"]},
            {"ranges", ranges(owner)},
            {"status", "accepted matching source; current project activation is not inferred"},
            {"evidence",
             evidence("game/accepted/rom-owners.json", "generated ownership metadata", 0,
                      owner.contains("excludedIndex")
                          ? "/excludedRegions/" + QString::number(owner["excludedIndex"].toInt())
                          : "/sources/" + QString::number(index))},
            {"next", QJsonArray{QJsonObject{
                         {"op", "read"}, {"path", owner["source"]}, {"line", 1}, {"count", 80}}}}};
}
QJsonObject memberRow(const QJsonObject &owner, int index, const QString &name) {
    auto row = ownerRow(owner, index);
    auto member = owner["targetRanges"].toObject()[name].toArray();
    if (member.isEmpty())
        return row;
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

QJsonArray ownersAt(const AgentOwnership &ownership, qint64 address) {
    QJsonArray result;
    for (const auto &part : ownership.partsAt(address, "ram")) {
        auto candidate =
            memberRow(ownership.owners.at(part.owner).toObject(), part.owner, part.symbol);
        candidate["relation"] = address == part.address ? "same RAM entry" : "within RAM range";
        candidate["qualification"] = "Address correspondence only. Overlays can reuse RAM; "
                                     "verify the ROM range and loading context.";
        result.append(candidate);
    }
    return result;
}

QJsonArray placements(const QJsonObject &index, qint64 offset, qint64 size) {
    QJsonArray result;
    for (const auto &v : index["placements"].toArray()) {
        const auto p = v.toObject();
        const auto start = p["start"].toInteger();
        if (offset >= start && offset + size <= p["end"].toInteger()) {
            const auto address = p["address"].toInteger() + offset - start;
            result.append(QJsonObject{{"name", p["name"]},
                                      {"ramAddress", address},
                                      {"ramAddressHex", hex(address)},
                                      {"romOffset", offset},
                                      {"size", size}});
        }
    }
    return result;
}
QJsonObject regionRow(const QJsonObject &region, const QJsonObject &index) {
    const auto offset = region["offset"].toInteger();
    return {{"kind", "region"},
            {"name", region["name"]},
            {"regionKind", region["kind"]},
            {"romOffset", offset},
            {"romOffsetHex", hex(offset)},
            {"size", region["size"]},
            {"assembly", region["assembly"]},
            {"placements", placements(index, offset, region["size"].toInteger())},
            {"status", "physical US Rev 0 source range; placements are possible loading contexts"},
            {"evidence", evidence("game/accepted/rom-index.json", "generated ROM/overlay map")},
            {"next", QJsonArray{QJsonObject{{"op", "region"}, {"name", region["name"]}}}}};
}

void collectAliases(const QJsonValue &value, const QString &path, const QString &pointer,
                    QVector<IndexedAlias> &result) {
    if (value.isArray()) {
        const auto arr = value.toArray();
        for (int i = 0; i < arr.size(); ++i)
            collectAliases(arr[i], path, pointer + '/' + QString::number(i), result);
        return;
    }
    if (!value.isObject())
        return;
    const auto obj = value.toObject();
    for (auto it = obj.begin(); it != obj.end(); ++it) {
        auto escaped = it.key();
        escaped.replace('~', "~0").replace('/', "~1");
        const auto at = pointer + '/' + escaped;
        if ((it.key() == "symbols" || it.key() == "bindings") && it.value().isObject()) {
            const auto bindings = it.value().toObject();
            for (auto b = bindings.begin(); b != bindings.end(); ++b) {
                const auto addr = agentBindingAddress(b.value());
                if (!addr)
                    continue;
                auto key = b.key();
                key.replace('~', "~0").replace('/', "~1");
                result.append(IndexedAlias{b.key(), path, at + '/' + key, *addr});
            }
        }
        collectAliases(it.value(), path, at, result);
    }
}

void aliases(const QJsonValue &value, const QString &path, const QString &pointer,
             QJsonArray &result) {
    QVector<IndexedAlias> bindings;
    collectAliases(value, path, pointer, bindings);
    for (const auto &binding : bindings) {
        const qint64 address = binding.ramAddress;
        result.append(QJsonObject{
            {"kind", "alias"},
            {"name", binding.name},
            {"path", path},
            {"ramAddress", address},
            {"ramAddressHex", hex(address)},
            {"status", "editor module binding; descriptive name is not proof of game semantics"},
            {"evidence",
             evidence(path, "shipped editor adaptation metadata", 0, binding.jsonPointer)},
            {"next",
             QJsonArray{QJsonObject{{"op", "read"}, {"path", path}, {"line", 1}, {"count", 80}}}}});
    }
}

QStringList packageFiles(const QDir &root, const QString &folder) {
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
QJsonArray moduleAliases(const QDir &root, const QStringList &files) {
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

QJsonArray notes() {
    return {
        "This index describes shipped source and metadata. Inspect the current project and "
        "build plan to determine which adaptation is installed.",
        "Linker bindings are dependencies, not a complete call graph or proven calls, reads or writes.",
        "RAM locations may belong to several overlays. No candidate is assumed to be currently loaded.",
        "Documentation and descriptive names are leads. Matching source proves bytes, not every "
        "semantic name or runtime predicate. Test relevant exported game paths."};
}
} // namespace lordly::agent_knowledge
