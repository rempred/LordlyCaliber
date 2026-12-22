#include "engine/bugfix_pack.h"
#include "engine/shiftable_manifest.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>

namespace lordly {

const QVector<BugfixDefinition> &BugfixPack::catalog() {
    static const QVector<BugfixDefinition> defs = [] {
        QFile file(":/game/tools/bugfixes.json");
        if (!file.open(QIODevice::ReadOnly))
            throw Error("Missing embedded bugfix catalog");
        QJsonParseError err{};
        const auto doc = QJsonDocument::fromJson(file.readAll(), &err);
        if (err.error != QJsonParseError::NoError || !doc.isObject())
            throw Error("Invalid embedded bugfix catalog");
        const auto entries = doc.object()["fixes"].toArray();
        QVector<BugfixDefinition> out;
        out.reserve(entries.size());
        QSet<QString> seen;
        for (const auto &v : entries) {
            const auto o = v.toObject();
            BugfixDefinition d;
            d.id = o["id"].toString();
            d.catalogNumber = o["catalogNumber"].toString();
            d.tier = o["tier"].toInt();
            d.subgroup = o["subgroup"].toString();
            d.title = o["title"].toString();
            d.summary = o["summary"].toString();
            d.balanceWarning = o["balanceWarning"].toString();
            d.subBugCount = std::max(1, o["subBugCount"].toInt(1));
            for (const auto &s : o["scopes"].toArray())
                d.scopes << s.toString();
            if (d.id.isEmpty() || seen.contains(d.id) || d.tier < 1 || d.tier > 5)
                throw Error("Invalid bugfix definition in catalog: " + d.id);
            seen.insert(d.id);
            out.append(std::move(d));
        }
        return out;
    }();
    return defs;
}

const BugfixDefinition *BugfixPack::find(const QString &id) {
    for (const auto &d : catalog())
        if (d.id == id)
            return &d;
    return nullptr;
}

int BugfixPack::totalVerifiedBugCount() {
    int total = 0;
    for (const auto &d : catalog())
        total += d.subBugCount;
    return total;
}

QSet<QString> BugfixPack::tierIds(int tier) {
    QSet<QString> out;
    for (const auto &d : catalog())
        if (d.tier == tier)
            out.insert(d.id);
    return out;
}

QSet<QString> BugfixPack::corePresetIds() {
    return tierIds(1);
}

QSet<QString> BugfixPack::recommendedPresetIds() {
    QSet<QString> out;
    for (const auto &d : catalog())
        if (d.tier != 3)
            out.insert(d.id);
    return out;
}

BugfixPack BugfixPack::load(const Rom &rom) {
    BugfixPack pack;
    try {
        rom.requireSupported();
        if (rom.revision() != 0)
            throw Error("Vanilla bugfix toggles require US revision zero");
        if (const auto manifest = ShiftableManifest::read(rom)) {
            for (const auto &id : manifest->bugfixes) {
                if (find(id)) {
                    pack.enabled_.insert(id);
                    pack.loaded_.insert(id);
                }
            }
        }
    } catch (const Error &e) {
        pack.unavailable_ = QString::fromUtf8(e.what());
    }
    return pack;
}

void BugfixPack::setEnabled(const QString &id, bool on) {
    if (!available())
        throw Error(unavailable_);
    if (!find(id))
        throw Error("Unknown bugfix ID: " + id);
    if (on)
        enabled_.insert(id);
    else
        enabled_.remove(id);
}

void BugfixPack::setEnabledSet(const QSet<QString> &ids) {
    if (!available())
        throw Error(unavailable_);
    for (const auto &id : ids)
        if (!find(id))
            throw Error("Unknown bugfix ID: " + id);
    enabled_ = ids;
}

QJsonArray BugfixPack::json() const {
    QStringList sorted = enabled_.values();
    std::sort(sorted.begin(), sorted.end());
    QJsonArray out;
    for (const auto &id : sorted)
        out.append(id);
    return out;
}

void BugfixPack::apply(const QJsonArray &array) {
    QSet<QString> next;
    for (const auto &v : array) {
        if (!v.isString())
            throw Error("Invalid bugfix entry: expected string ID");
        const QString id = v.toString();
        if (!find(id))
            throw Error("Unknown bugfix ID in project: " + id);
        next.insert(id);
    }
    if (next != enabled_)
        setEnabledSet(next);
}

} // namespace lordly
