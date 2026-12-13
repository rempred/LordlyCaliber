#pragma once
#include <QJsonArray>
#include <QJsonObject>
#include <QString>

namespace lordly::agent_targets {
// IDO imports remain inspectable even though the KMC rebuild excludes them.
inline QJsonArray sources(const QJsonObject &catalog) {
    auto rows = catalog["sources"].toArray();
    int index = -1;
    for (const auto &v : catalog["excludedRegions"].toArray()) {
        ++index;
        auto part = v.toObject();
        if (part["kind"] != "text") continue;
        const auto symbol = part["symbol"].toString();
        part["code"] = 1;
        part["section"] = ".text";
        auto sourcePath = part["source"].toString();
        const QString prefix = "game/accepted/library/";
        if (sourcePath.startsWith(prefix)) sourcePath.remove(0, prefix.size());
        rows.append(QJsonObject{{"name", symbol}, {"source", part["source"]},
                                {"sourcePath", sourcePath},
                                {"excludedIndex", index}, {"compilerProfile", part["compilerProfile"]},
                                {"targets", QJsonArray{symbol}}, {"parts", QJsonArray{part}},
                                {"members", QJsonArray{part}},
                                {"targetRanges", QJsonObject{{symbol, QJsonArray{part}}}}});
    }
    return rows;
}

inline QString resolve(const QJsonObject &source, const QString &query) {
    for (const auto &t : source["targets"].toArray())
        if (!t.toString().compare(query, Qt::CaseInsensitive)) return t.toString();
    for (const auto &v : source["members"].toArray()) {
        const auto member = v.toObject();
        if (!member["ownerSymbol"].toString().compare(query, Qt::CaseInsensitive))
            return member["symbol"].toString();
    }
    return {};
}
} // namespace lordly::agent_targets
