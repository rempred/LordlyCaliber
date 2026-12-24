#include "rebuild/bugfix_transforms.h"
#include "engine/bugfix_pack.h"
#include "engine/project.h"
#include "engine/rom.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <algorithm>

namespace lordly {
namespace {

struct BugfixTransformSpec {
    QString unitPath;
    QString symbol;
    QByteArray anchor;
    QByteArray replacement;
    bool allOccurrences = false;
};

const QMap<QString, QVector<BugfixTransformSpec>> &transformCatalog() {
    static const QMap<QString, QVector<BugfixTransformSpec>> specs = [] {
        QFile file(":/game/tools/bugfixes.json");
        if (!file.open(QIODevice::ReadOnly))
            throw Error("Missing embedded bugfix transform catalog");
        QJsonParseError err{};
        const auto doc = QJsonDocument::fromJson(file.readAll(), &err);
        if (err.error != QJsonParseError::NoError || !doc.isObject())
            throw Error("Invalid embedded bugfix transform catalog");
        QMap<QString, QVector<BugfixTransformSpec>> out;
        for (const auto &v : doc.object()["fixes"].toArray()) {
            const auto o = v.toObject();
            const QString id = o["id"].toString();
            QVector<BugfixTransformSpec> list;
            for (const auto &tv : o["transforms"].toArray()) {
                const auto to = tv.toObject();
                BugfixTransformSpec t;
                t.unitPath = to["unitPath"].toString();
                t.symbol = to["symbol"].toString();
                t.anchor = to["anchor"].toString().toUtf8();
                t.replacement = to["replacement"].toString().toUtf8();
                t.allOccurrences = to["allOccurrences"].toBool(false);
                list.append(std::move(t));
            }
            out.insert(id, std::move(list));
        }
        return out;
    }();
    return specs;
}

} // namespace

void addBugfixContributions(const Project &project, ShiftableComposer &composer,
                            ShiftableManifest &manifest, bool relocateAffinity,
                            bool relocateShops, bool relocatePersuasion, bool expandedArmies) {
    if (project.rom().revision() != 0)
        return;
    const auto tools = project.tools() ? *project.tools() : ToolSettings::load(project.rom());
    const auto &pack = tools.bugfixes();
    if (!pack.available() || !pack.anyEnabled())
        return;

    QStringList sorted = pack.enabled().values();
    std::sort(sorted.begin(), sorted.end());
    manifest.bugfixes = pack.enabled();

    const auto &catalog = transformCatalog();
    for (const QString &id : std::as_const(sorted)) {
        const auto it = catalog.constFind(id);
        if (it == catalog.constEnd() || it->isEmpty())
            throw Error("Missing transform specification for bugfix: " + id);

        // Group transforms by (unitPath, symbol) so each contribution applies cleanly
        // in deterministic order under Layer::Bugfix.
        struct Key {
            QString unitPath;
            QString symbol;
            bool operator<(const Key &o) const {
                return unitPath == o.unitPath ? symbol < o.symbol : unitPath < o.unitPath;
            }
        };
        QMap<Key, QVector<ShiftableAnchoredEdit>> grouped;
        for (const auto &t : *it) {
            if (relocateAffinity && id == "fix_leader_affinity_fallthrough_and_petrify" &&
                t.symbol == "battle_compute_leader_class_bonus") {
                continue;
            }
            if (relocateShops &&
                (t.symbol == "func_001977E0" || t.symbol == "func_0019A294")) {
                continue;
            }
            if (relocatePersuasion && id == "wild_monster_talk_table_and_target_fixes" &&
                t.symbol == "func_00214750") {
                continue;
            }
            if (expandedArmies && id == "pool_exhaustion_guards" &&
                t.symbol == "func_0023B048") {
                continue;
            }
            grouped[{t.unitPath, t.symbol}].append({t.anchor, t.replacement, t.allOccurrences});
        }
        for (auto git = grouped.begin(); git != grouped.end(); ++git) {
            ShiftableSourceContribution c;
            c.sourceId = "bugfix:" + id;
            c.unitPath = git.key().unitPath;
            c.symbol = git.key().symbol;
            c.layer = ShiftableSourceContribution::Layer::Bugfix;
            c.kind = ShiftableSourceContribution::Kind::AnchoredTransform;
            c.transforms = std::move(git.value());
            composer.add(std::move(c));
        }
    }
}

} // namespace lordly
