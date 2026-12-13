#include "app/agent_targets.h"
#include <QHash>

namespace lordly::agent_targets {
// IDO imports remain inspectable even though the KMC rebuild excludes them.
QJsonArray sources(const QJsonObject &catalog, const QJsonArray &imports) {
    auto rows = catalog["sources"].toArray();
    // Older producers list their physical aliases only in the import manifest.
    QHash<QString, QJsonArray> members;
    for (const auto &v : imports) {
        const auto item = v.toObject();
        members.insert(item["file"].toString(), item["owners"].toArray());
    }
    for (qsizetype i = 0; i < rows.size() && !members.isEmpty(); ++i) {
        auto source = rows.at(i).toObject();
        if (!source.contains("members")) {
            source["members"] = members.value(source["source"].toString());
            rows[i] = source;
        }
    }
    int index = -1;
    for (const auto &v : catalog["excludedRegions"].toArray()) {
        ++index;
        auto part = v.toObject();
        if (part["kind"] != "text")
            continue;
        const auto symbol = part["symbol"].toString();
        part["code"] = 1;
        part["section"] = ".text";
        auto sourcePath = part["source"].toString();
        const QString prefix = "game/accepted/library/";
        if (sourcePath.startsWith(prefix))
            sourcePath.remove(0, prefix.size());
        rows.append(QJsonObject{{"name", symbol},
                                {"source", part["source"]},
                                {"sourcePath", sourcePath},
                                {"excludedIndex", index},
                                {"compilerProfile", part["compilerProfile"]},
                                {"targets", QJsonArray{symbol}},
                                {"parts", QJsonArray{part}},
                                {"members", QJsonArray{part}},
                                {"targetRanges", QJsonObject{{symbol, QJsonArray{part}}}}});
    }
    return rows;
}

QString resolve(const QJsonObject &source, const QString &query) {
    if (query.isEmpty())
        return {};
    for (const auto &t : source["targets"].toArray())
        if (!t.toString().compare(query, Qt::CaseInsensitive))
            return t.toString();
    for (const auto &v : source["members"].toArray()) {
        const auto member = v.toObject();
        if (!member["ownerSymbol"].toString().compare(query, Qt::CaseInsensitive))
            return member["symbol"].toString();
    }
    return {};
}
QStringList aliases(const QJsonObject &source, const QString &target) {
    QStringList names;
    for (const auto &v : source["members"].toArray()) {
        const auto m = v.toObject();
        const auto alias = m["ownerSymbol"].toString();
        if (!alias.isEmpty() && alias != m["symbol"] && (target.isEmpty() || m["symbol"] == target))
            names.append(alias);
    }
    return names;
}

QString searchText(const QJsonObject &source) {
    QStringList names{source["name"].toString(), source["source"].toString()};
    for (const auto &v : source["targets"].toArray())
        names.append(v.toString());
    names += aliases(source);
    names += source["bindings"].toObject().keys();
    return names.join(' ');
}
} // namespace lordly::agent_targets
