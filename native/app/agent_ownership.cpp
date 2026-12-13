#include "app/agent_ownership.h"
#include "app/agent_knowledge.h"
#include "app/agent_targets.h"
#include "engine/rom.h"
#include <QDateTime>
#include <QFileInfo>
#include <QMutex>
#include <QMutexLocker>

namespace lordly {
// Preserve catalog order and the first matching part of each owner, including overlays.
QMap<int, AgentOwnership::Part> AgentOwnership::partsAt(qint64 address,
                                                        const QString &space) const {
    QMap<int, Part> matches;
    const bool ram = space == "ram";
    for (const auto &part : parts_) {
        const auto start = ram ? part.address : part.romOffset;
        if (address >= start && address < start + part.size && !matches.contains(part.owner))
            matches.insert(part.owner, part);
    }
    return matches;
}

QString AgentOwnership::cacheKey(const QDir &root) {
    const QFileInfo ownersInfo(root.filePath("game/accepted/rom-owners.json"));
    return root.canonicalPath() + '|' + QString::number(ownersInfo.size()) + '|' +
           QString::number(ownersInfo.lastModified().toMSecsSinceEpoch());
}

// Search requires the import manifest. Symbol lookup also supports older packages without it.
std::shared_ptr<const AgentOwnership> AgentOwnership::load(const QDir &root, Use use) {
    using agent_knowledge::json;
    const auto key = cacheKey(root);
    static QMutex mutex;
    static QHash<QString, std::shared_ptr<const AgentOwnership>> cache;
    {
        QMutexLocker lock(&mutex);
        if (auto found = cache.value(key))
            return found;
    }
    auto data = std::make_shared<AgentOwnership>();
    data->catalog = json(root, "game/accepted/rom-owners.json");
    data->index = json(root, "game/accepted/rom-index.json");
    const bool valid = data->catalog["sources"].isArray() && data->index["regions"].isArray();
    if (use == Search && !valid)
        throw Error("Invalid packaged ownership or ROM index");
    const bool hasImports = QFileInfo::exists(root.filePath("game/accepted/library-imports.json"));
    if (use == Search || hasImports)
        data->imports = json(root, "game/accepted/library-imports.json")["imports"].toArray();
    data->owners = agent_targets::sources(data->catalog, data->imports);
    if (use == Symbols && (data->owners.isEmpty() || !data->index["regions"].isArray()))
        throw Error("Invalid packaged ROM ownership or index metadata");

    data->searchTexts.reserve(data->owners.size());
    for (int i = 0; i < data->owners.size(); ++i) {
        const auto owner = data->owners.at(i).toObject();
        data->ownerBySourcePath.insert(owner["sourcePath"].toString(), i);
        data->searchTexts.append(agent_targets::searchText(owner).toLower());
        const auto bindings = owner["bindings"].toObject();
        for (auto it = bindings.begin(); it != bindings.end(); ++it)
            data->bindings.append({i, it.key(), it.value()});
        for (const auto &v : owner["parts"].toArray()) {
            const auto part = v.toObject();
            data->parts_.append({i, part["start"].toInteger(), part["address"].toInteger(),
                                 part["size"].toInteger(), part["symbol"].toString()});
        }
    }
    // Only share packages accepted by both consumers.
    if (valid && hasImports && !data->owners.isEmpty()) {
        QMutexLocker lock(&mutex);
        if (cache.size() >= 4)
            cache.clear();
        cache.insert(key, data);
    }
    return data;
}
} // namespace lordly
