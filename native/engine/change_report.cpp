#include "engine/mission_tables.h"
#include "engine/agent_activity.h"
#include "engine/consumable_tree.h"
#include "engine/project.h"
#include "rebuild/user_patches.h"
#include "engine/weapon_status.h"
#include "engine/squad_members.h"
#include "engine/event_script.h"
#include <QFileInfo>
#include <QJsonArray>
#include <QRegularExpression>
#include <algorithm>

namespace lordly {
namespace {
QString quoted(QString text) {
    text.replace('\\', "\\\\").replace('\r', "\\r").replace('\n', "\\n").replace('"', "\\\"");
    return '"' + text + '"';
}
QString transition(const QString &label, const QString &before, const QString &after) {
    return label + ": " + before + " → " + after;
}
QString number(int value) {
    return QString::number(value);
}
QString friendly(QString key) {
    key.replace(QRegularExpression("([a-z])([A-Z])"), "\\1 \\2");
    if (!key.isEmpty())
        key[0] = key[0].toUpper();
    return key;
}
// Used only for structured numeric settings, never binary artwork/ROM payloads.
QString scalar(const QJsonValue &value) {
    if (value.isUndefined() || value.isNull())
        return "None";
    if (value.isBool())
        return value.toBool() ? "On" : "Off";
    if (value.isString())
        return quoted(value.toString());
    return QString::number(value.toDouble(), 'g', 12);
}
void settings(QStringList &out, const QJsonValue &before, const QJsonValue &after,
              const QString &label = {}) {
    if (before == after)
        return;
    if (before.isObject() || after.isObject()) {
        const auto a = before.toObject(), b = after.toObject();
        auto keys = a.keys();
        for (const auto &key : b.keys())
            if (!keys.contains(key))
                keys << key;
        std::sort(keys.begin(), keys.end());
        for (const auto &key : keys) {
            if (key == "version" || key == "schemaVersion")
                continue;
            settings(out, a[key], b[key],
                     label.isEmpty() ? friendly(key) : label + " / " + friendly(key));
        }
    } else if (before.isArray() || after.isArray()) {
        const auto a = before.toArray(), b = after.toArray();
        for (int i = 0; i < std::max(a.size(), b.size()); ++i)
            settings(out, a.at(i), b.at(i), label + QString(" [%1]").arg(i));
    } else
        out << transition(label, scalar(before), scalar(after));
}
template <class T>
QStringList rowChanges(const QVector<T> &a, const QVector<T> &b, const QString &label) {
    QStringList lines;
    for (int i = 0; i < std::max(a.size(), b.size()); ++i) {
        if (i >= a.size())
            lines << QString("Added %1 %2").arg(label).arg(i + 1);
        else if (i >= b.size())
            lines << QString("Removed %1 %2").arg(label).arg(i + 1);
        else if (a[i] != b[i])
            lines << QString("Updated %1 %2").arg(label).arg(i + 1);
    }
    return lines;
}
int fieldValue(const QByteArray &bytes, const Field &field) {
    int value = field.width == 2 ? u16(bytes, field.offset) : u8(bytes, field.offset);
    if (field.bits < 8)
        value = (value >> field.shift) & field.maximum();
    return field.signedValue && value >= 128 ? value - 256 : value;
}
} // namespace

QString ChangeReport::text() const {
    QStringList lines{"Lordly Caliber — Project changes", "Comparison ROM: " + source,
                      "Changes are relative to this comparison ROM, including saved project edits.",
                      "Unapplied form input and the separate Save workspace are not included. Unknown game code and data are preserved, not interpreted as editable fields.", ""};
    if (entries.isEmpty())
        lines << "No project changes.";
    QString area;
    for (const auto &entry : entries) {
        if (area != entry.area) {
            area = entry.area;
            lines << "" << area << QString(area.size(), '=');
        }
        lines << entry.subject;
        for (const auto &detail : entry.details)
            lines << "  - " + detail;
    }
    return lines.join('\n') + '\n';
}

ChangeReport Project::compareWithRom(Rom rom) const {
    rom.requireSupported();
    if (rom.revision() != rom_.revision()) throw Error("Choose a comparison ROM of the same game revision.");
    auto current = *this, reference = Project::fromRom(std::move(rom), catalog_);
    auto load = [](Project &p) {
        p.loadTexts(); p.loadPromotion(); p.loadShops(); p.loadConsumableEffects(); p.loadTools();
        p.loadEncounters(); p.loadScenarios(); p.loadWorld(); p.loadTraining(); p.loadMapEdits();
        p.loadScenePrograms(); p.loadSceneEvents(); p.loadDialogues(); p.loadCategoryIcons();
        p.loadIconArtwork(); p.loadAvatarArtwork(); p.loadArmyArtwork(); p.loadCombatArtwork();
        p.loadAnimationRoutes(); p.loadAnimationOverrides(); p.loadAnimationSequences();
        if (!p.rom().revision()) {p.loadAttacks();p.loadCampaignMap();p.loadGraduationOath();}
    };
    load(current); load(reference);
    return current.changeReport(&reference);
}

ChangeReport Project::changeReport(const Project *reference) const {
    const auto &baseRom = reference ? reference->rom_ : rom_;
    ChangeReport report;
    report.source = QFileInfo(baseRom.sourcePath()).fileName();
    if (report.source.isEmpty())
        report.source = "Loaded ROM";
    auto add = [&](QString area, QString title, QStringList details, EditLocation location = {}) {
        if (location.editor.isEmpty() && area != "Imported project data") location.editor = area;
        if (!details.isEmpty())
            report.entries << ProjectChange{area, title, details, location};
    };
    const auto previousPatches = reference ? reference->codePatches() : QJsonArray{};
    if (codePatches() != previousPatches) {
        QStringList details;
        for (const auto &v : codePatches()) {
            const auto patch = v.toObject();
            const QString loc = patch.contains("module")
                                    ? ("module " + patch["module"].toString())
                                : isExpansionPakPatch(patch)
                                    ? QStringLiteral("Expansion Pak 0x80500000+ · requires 8 MiB RAM")
                                    : QString("ROM 0x%1 · RAM 0x%2")
                                          .arg(parsePatchInteger(patch["offset"]), 0, 16)
                                          .arg(parsePatchInteger(patch["address"]), 0, 16);
            details << QString("%1 (%2, %3, %4)")
                           .arg(patch["id"].toString(), patch["language"].toString(), loc,
                                patch["enabled"].toBool(true) ? "enabled" : "disabled");
        }
        if (details.isEmpty()) details << "All custom code patches removed";
        add("Code patches", "Project-owned game code", details);
    }
    auto className = [&](int id) {
        return id >= 0 && id < records(Table::Classes).size()
                   ? QString("%1 (class %2)").arg(record(Table::Classes, id).name).arg(id)
                   : QString("Class %1").arg(id);
    };
    auto itemName = [&](int id, bool consumable = false) {
        const auto table = consumable ? Table::Consumables : Table::Items;
        const int row = id;
        if (!id)
            return QString("None");
        return row >= 0 && row < records(table).size()
                   ? QString("%1 (%2)").arg(record(table, row).name).arg(id)
                   : QString("Item %1").arg(id);
    };
    auto choice = [&](const Field &field, int value, bool original) {
        if (field.choices == "CLASS_NAMES") {
            if (original && reference && value >= 0 && value < reference->records(Table::Classes).size())
                return reference->record(Table::Classes,value).name+QString(" (%1)").arg(value);
            if (original && originalClasses_ && value >= 0 &&
                value < originalClasses_->entries().size())
                return decodeText(originalClasses_->entries()[value].name) +
                       QString(" (%1)").arg(value);
            return className(value);
        }
        if (field.choices == "ITEM_NAMES")
            return itemName(value);
        if (field.bits == 1 && !field.signedValue && field.choices.isEmpty())
            return value ? QString("On") : QString("Off");
        const auto label = catalog_[field.choices].toObject()[number(value)].toString();
        return label.isEmpty() ? number(value) : label + QString(" (%1)").arg(value);
    };
    for (const auto table : {Table::Classes, Table::Items, Table::Consumables}) {
        const auto area = table == Table::Classes ? "Classes"
                          : table == Table::Items ? "Items and equipment"
                                                  : "Consumables";
        for (const auto &row : records(table)) {
            const bool added = reference ? row.id >= reference->records(table).size() : (table == Table::Classes && originalClasses_ &&
                                row.id >= originalClasses_->entries().size()) ||
                               (table == Table::Items && originalItems_ &&
                                row.id >= originalItems_->entries().size()) ||
                               (table == Table::Consumables && originalConsumables_ &&
                                row.id >= originalConsumables_->entries().size());
            QStringList lines;
            if (added)
                lines << (table == Table::Classes       ? "Added class; initial field values follow."
                          : table == Table::Consumables ? "Added consumable; initial field values follow."
                                                        : "Added item; initial field values follow.");
            if (reference && !added && row.name != reference->record(table, row.id).name)
                lines << transition("Name", quoted(reference->record(table, row.id).name), quoted(row.name));
            if (!reference && table == Table::Classes && classNames_.contains(row.id) && !added)
                lines << transition("Name", quoted(decodeText(classAsset(row.id).name)),
                                    quoted(row.name));
            if (table == Table::Items && originalItems_) {
                const auto after = itemNameFont(itemNameBytes(row.id));
                const auto label = [](ItemNameFont font) { return font == ItemNameFont::Small ? "Small" : "Normal"; };
                if (added) {
                    lines << QString("Name font: %1").arg(label(after));
                } else {
                    const auto before = reference ? reference->itemNameBytes(row.id)
                                                  : originalItems_->entries()[row.id].name;
                    if (!reference && decodeText(before) != row.name)
                        lines << transition("Name", quoted(decodeText(before)), quoted(row.name));
                    if (itemNameFont(before) != after)
                        lines << transition("Name font", label(itemNameFont(before)), label(after));
                }
            }
            if (table == Table::Consumables && originalConsumables_) {
                const auto after = itemNameFont(consumableNameBytes(row.id));
                const auto label = [](ItemNameFont font) { return font == ItemNameFont::Small ? "Small" : "Normal"; };
                if (added) {
                    lines << QString("Name font: %1").arg(label(after));
                } else {
                    const auto before = reference ? reference->consumableNameBytes(row.id)
                                                  : originalConsumables_->entries()[row.id].name;
                    if (!reference && decodeText(before) != row.name)
                        lines << transition("Name", quoted(decodeText(before)), quoted(row.name));
                    if (itemNameFont(before) != after)
                        lines << transition("Name font", label(itemNameFont(before)), label(after));
                }
            }
            for (const auto &field : fields(table)) {
                if (field.offset < 4) continue; // Relocated name pointers are not user edits.
                const auto before = fieldValue(reference && !added ? reference->record(table,row.id).bytes : row.original, field),
                           after = fieldValue(row.bytes, field);
                if (added || before != after) {
                    const auto label = field.group + " / " + field.label;
                    lines << (added ? label + ": " + choice(field, after, false)
                                    : transition(label, choice(field, before, true),
                                                 choice(field, after, false)));
                }
            }
            if (table == Table::Items) {
                const auto &beforeBytes = reference && !added ? reference->record(table, row.id).bytes : row.original;
                const int beforeStatus = u8(beforeBytes, WeaponStatus::offset) & WeaponStatus::mask;
                const int afterStatus = u8(row.bytes, WeaponStatus::offset) & WeaponStatus::mask;
                if (added || beforeStatus != afterStatus) {
                    lines << (added ? "Status effect on hit: " + WeaponStatus::name(afterStatus)
                                    : transition("Status effect on hit", WeaponStatus::name(beforeStatus),
                                                 WeaponStatus::name(afterStatus)));
                }
            }
            add(area, QString("%1 (ID %2)").arg(row.name).arg(row.id), lines, {tableKey(table), row.id});
        }
    }
    if (attacks_ && (reference || attacks_->modified())) {
        const auto original = reference && reference->attacks_ ? *reference->attacks_ : AttackData::load(baseRom);
        for (int id = 1; id < attacks_->entries().size(); ++id) {
            const auto &after = attacks_->entry(id);
            const bool added = id >= original.entries().size();
            if (!added && after == original.entry(id)) continue;
            QStringList lines;
            if (added) lines << "Added independent attack.";
            const auto before = added ? Attack{} : original.entry(id);
            if (added || before.name != after.name || before.dynamicName != after.dynamicName)
                lines << (added ? "Name: " + AttackData::displayName(after)
                                : transition("Name", AttackData::displayName(before), AttackData::displayName(after)));
            if (added || before.nameGroup != after.nameGroup) lines << "Name sharing updated.";
            const QMap<int, QString> fields{{0,"Execution family ID"},{1,"Element"},{2,"Native target selector ID"},
                {3,"Main effect"},{4,"Calculation"},{5,"Native condition ID"},{6,"Native secondary kind ID"},
                {7,"Native secondary effect ID"},{8,"Native secondary calculation ID"},{9,"Native secondary activation ID"},
                {10,"D10 (unidentified)"},{11,"D11 (unidentified)"}};
            for (auto it = fields.begin(); it != fields.end(); ++it) {
                const int value = u8(after.data, it.key());
                if (!added && value == u8(before.data, it.key())) continue;
                const auto choices = it.key()==1 ? AttackData::elements() : it.key()==3 ? AttackData::effects() :
                                     it.key()==4 ? AttackData::calculations() : QMap<int,QString>{};
                const auto name = [&](int n) { return choices.value(n, number(n)); };
                lines << (added ? it.value()+": "+name(value) : transition(it.value(),name(u8(before.data,it.key())),name(value)));
            }
            const auto describe = [](const Attack &a) {
                return QJsonObject{{"targetPattern",a.targetPattern},{"targetSide",a.targetSide},{"targetPositionsMask",a.targetMask},
                    {"numberOfStrikes",a.strikeCount},
                    {"attackPlayback", a.playback ? "One strike — hit all targets together" : "Native playback"},
                    {"incomingPowerPercent",a.powerPercent},{"additionalStatusId",a.status},{"activationConditionId",a.condition},
                    {"chancePercent",a.chance},{"drainOrRecoilId",a.afterEffect},{"amountBasisId",a.afterBasis},
                    {"amountPercent",a.afterPercent},{"behaviorOrigin",a.behavior},{"animationOrigin",a.animation}};
            };
            settings(lines, added ? QJsonObject{} : describe(before), describe(after));
            add("Attacks", QString("%1 (ID %2)").arg(AttackData::displayName(after)).arg(id),lines,{"attacks",id});
        }
    }
    {
        const auto before = reference ? reference->weaponTypes_.names()
                            : originalItems_ ? originalItems_->weaponTypes().names() : QJsonObject{};
        QStringList lines;
        settings(lines, before, weaponTypes_.names(), "Weapon type");
        add("Items and equipment", "Named weapon types", lines, {"items"});
    }
    if (!rom_.revision()) {
        QStringList lines;
        settings(lines, reference ? reference->movementTypes_.json() : MovementTypes::load(rom_).json(),
                 movementTypes_.json(), "Movement types");
        add("Movement", "Types, speeds and terrain costs", lines, {"tools"});
    }
    if (!rom_.revision()) {
        const auto &before = reference ? reference->dayNightTransforms_ : DayNightTransforms{};
        if (dayNightTransforms_.rules() != before.rules()) {
            QStringList lines;
            auto describeClass = [&](int id) {
                return id >= 0 && id < records(Table::Classes).size()
                           ? QString("%1 (ID %2)").arg(record(Table::Classes, id).name.simplified()).arg(id)
                           : QString("Class %1").arg(id);
            };
            for (const auto &r : dayNightTransforms_.rules()) {
                QStringList flags;
                flags << (r.worldMapNightForm ? "World Map: night form" : "World Map: day form");
                if (r.daytimeSleep)
                    flags << "daytime sleep (Vampire)";
                if (r.swapPortrait)
                    flags << "swap generic portrait";
                lines << QString("%1 <-> %2 (%3)")
                             .arg(describeClass(r.dayClass), describeClass(r.nightClass),
                                  flags.join(", "));
            }
            if (lines.isEmpty())
                lines << "All day/night transformations cleared.";
            add("Classes", "Day / Night Transforms", lines, {"dayNightTransforms"});
        }
    }
    auto locationNames = campaignMap_;
    for (const auto &bank : texts_) {
        for (int id = 0; id < bank.entries.size(); ++id) {
            const auto &entry = bank.entries[id];
            const auto &baseBank = reference ? reference->texts_[bank.spec.id] : bank;
            const auto original = reference && id < baseBank.entries.size() ? baseBank.entries[id].bytes : entry.original;
            const bool added = reference ? id >= baseBank.entries.size() : bank.spec.id == "classes" && originalClasses_ &&
                               id >= (originalClasses_->entries().size() < 165
                                          ? originalClasses_->entries().size()
                                          : originalClasses_->entries().size() + 60);
            if (entry.bytes == original && !added)
                continue;
            QString subject = bank.spec.label + QString(" %1").arg(id);
            if (bank.spec.id == "locations") {
                if (!locationNames && !rom_.revision()) locationNames.emplace(rom_);
                const int location = id + 1;
                const auto name = !locationNames ? QString()
                    : location <= CampaignMap::nodeCount ? locationNames->name(location)
                                                          : locationNames->labels().value(location);
                subject = QString("Map location %1%2 description").arg(location)
                    .arg(name.isEmpty() ? QString() : " · " + name);
            }
            int recordId = id;
            for (const auto table : {Table::Classes, Table::Items, Table::Consumables})
                if (tableKey(table) == bank.spec.id)
                    for (const auto &row : records(table))
                        if ((table == Table::Classes ? classDescriptionIndex(row.id) : row.id) ==
                            id)
                            { subject = row.name + " description"; recordId = row.id; }
            add("Descriptions", subject,
                {added ? "Added: " + quoted(decodeText(entry.bytes))
                       : transition("Text", quoted(decodeText(original)),
                                    quoted(decodeText(entry.bytes)))}, {bank.spec.id, recordId, -1, "description"});
        }
    }
    if (promotion_ && (reference || promotion_->modified())) {
        auto p = *promotion_;
        if (reference) { const auto &a = *reference->promotion_; p.originalFamilies=a.families; p.originalGates=a.gates; p.originalMasks=a.masks; p.originalFlags=a.flags; }
        const auto a = p.originalFamilies["assignments"].toArray(),
                   b = p.families["assignments"].toArray();
        auto familyName = [](const QJsonObject &catalog, int id) {
            for (const auto &entry : catalog["families"].toArray())
                if (entry.toObject()["id"].toInt() == id)
                    return Promotion::familyName(entry.toObject());
            return QString("Family %1").arg(id);
        };
        const QStringList gates{
            "STR", "VIT", "INT", "MEN", "AGI", "DEX", "Minimum alignment", "Maximum alignment"};
        const auto originalAutomatic = reference ? reference->promotion_->automatic
                                                 : AutomaticPromotion::load(rom_);
        for (int id = 1; id < p.classCount(); ++id) {
            QStringList lines;
            const bool added = id >= a.size();
            for (int f = 0; f < 8; ++f) {
                const int after = u8(p.gates, id * 8 + f);
                if (added || after != u8(p.originalGates, id * 8 + f))
                    lines << transition(
                        gates[f], added ? "Not present" : number(u8(p.originalGates, id * 8 + f)),
                        number(after));
            }
            for (const auto &route : p.automatic.routes(id))
                for (int f = 0; f < 8; ++f)
                    if (p.automatic.supports(route.id, f) && originalAutomatic.supports(route.id, f) &&
                        p.automatic.value(route.id, f) != originalAutomatic.value(route.id, f))
                        lines << transition(route.label + " · " + gates[f],
                                            number(originalAutomatic.value(route.id, f)),
                                            number(p.automatic.value(route.id, f)));
            if (added || a[id] != b[id])
                lines << transition(
                    "Family", added ? "Not present" : familyName(p.originalFamilies, a[id].toInt()),
                    familyName(p.families, b[id].toInt()));
            for (const auto &part :
                 {qMakePair(QString("Compatibility mask"), qMakePair(p.originalMasks, p.masks)),
                  qMakePair(QString("Equipment availability flags"),
                            qMakePair(p.originalFlags, p.flags))})
                if (added || part.second.first[id] != part.second.second[id])
                    lines << transition(
                        part.first,
                        added ? "Not present"
                              : QString("0x%1").arg(u8(part.second.first, id), 2, 16, QChar('0')),
                        QString("0x%1").arg(u8(part.second.second, id), 2, 16, QChar('0')));
            add("Class promotion", className(id), lines, {"classes", id, -1, "promotionEditor"});
        }
        const auto original = p.originalFamilies["families"].toArray();
        for (const auto &entry : p.families["families"].toArray()) {
            const auto family = entry.toObject();
            QJsonValue before;
            for (const auto &old : original)
                if (old.toObject()["id"] == family["id"])
                    before = old;
            QStringList lines;
            settings(lines, before, family);
            add("Class families", family["name"].toString(), lines, {"family", family["id"].toInt()});
        }
    }
    if (shops_ && (reference || shops_->modified())) {
        auto stockText = [&](const QVector<quint16> &items, bool consumable = false) {
            QStringList names;
            for (auto id : items)
                names << itemName(id, consumable);
            return names.isEmpty() ? QString("Empty") : names.join(", ");
        };
        for (int id = 1; id < shops_->size(); ++id) {
            const auto a = reference ? (id < reference->shops_->size() ? reference->shops_->stock(id) : ShopStock{}) : shops_->originalStock(id);
            const auto &b = shops_->stock(id);
            QStringList lines;
            if (a.equipment != b.equipment)
                lines << transition("Equipment", stockText(a.equipment), stockText(b.equipment));
            if (a.consumables != b.consumables)
                lines << transition("Consumables", stockText(a.consumables, true),
                                    stockText(b.consumables, true));
            add("Shops", QString("Shop %1 · %2").arg(id).arg(shops_->locations(id).join(", ")),
                lines, {"shops", id});
        }
    }
    if (consumableEffects_ && (reference || consumableEffects_->modified())) {
        const auto originalEffects = ConsumableEffects::load(baseRom);
        const auto original = originalEffects.models();
        for (auto it = consumableEffects_->models().begin();
             it != consumableEffects_->models().end(); ++it) {
            QStringList lines;
            settings(lines, original[it.key()], it.value());
            add("Consumable effects", friendly(it.key()), lines);
        }
        auto summarizeTree = [](const QJsonArray &nodes) {
            QStringList parts;
            std::function<void(const QJsonArray &)> walk = [&](const QJsonArray &arr) {
                for (const auto &v : arr) {
                    const auto o = v.toObject();
                    if (o["type"].toString() == "if") {
                        parts << ConsumableTree::label(o);
                        walk(o["then"].toArray());
                        const auto el = o["else"].toArray();
                        if (!el.isEmpty()) {
                            parts << "ELSE";
                            walk(el);
                        }
                    } else {
                        parts << ConsumableTree::label(o);
                    }
                }
            };
            walk(nodes);
            return parts.isEmpty() ? QString("No steps") : parts.join("; ");
        };
        const auto oldTrees = originalEffects.trees();
        const auto newTrees = consumableEffects_->trees();
        QList<int> treeIds;
        for (const auto &k : oldTrees.keys())
            treeIds << k.toInt();
        for (const auto &k : newTrees.keys())
            if (!treeIds.contains(k.toInt()))
                treeIds << k.toInt();
        std::sort(treeIds.begin(), treeIds.end());
        for (int id : treeIds) {
            const auto key = QString::number(id);
            if (oldTrees[key] == newTrees[key])
                continue;
            const QString beforeText =
                oldTrees.contains(key) ? summarizeTree(oldTrees[key].toArray()) : QString("Retail effect");
            const QString afterText =
                newTrees.contains(key) ? summarizeTree(newTrees[key].toArray()) : QString("Retail effect");
            add("Consumable effects", itemName(id, true) + " / Custom effect tree",
                {transition("Effect tree", beforeText, afterText)}, {"consumables", id});
        }
        const auto oldVisuals = originalEffects.visuals();
        const auto newVisuals = consumableEffects_->visuals();
        QList<int> visualIds;
        for (const auto &k : oldVisuals.keys())
            visualIds << k.toInt();
        for (const auto &k : newVisuals.keys())
            if (!visualIds.contains(k.toInt()))
                visualIds << k.toInt();
        std::sort(visualIds.begin(), visualIds.end());
        for (int id : visualIds) {
            const auto key = QString::number(id);
            if (oldVisuals[key] == newVisuals[key])
                continue;
            const QString beforeText = oldVisuals.contains(key) ? QString("Custom visual") : QString("Retail visual");
            const QString afterText = newVisuals.contains(key) ? QString("Custom visual") : QString("Retail visual");
            add("Consumable effects", itemName(id, true) + " / Custom item visual",
                {oldVisuals.contains(key) && newVisuals.contains(key)
                     ? QString("Updated custom item visual.")
                     : transition("Item visual", beforeText, afterText)},
                {"consumables", id});
        }
    }
    if (tools_ && (reference || tools_->modified())) {
        QStringList lines;
        auto before = ToolSettings::load(baseRom).json(), after = tools_->json();
        const auto affinityBefore = before.take("leaderAffinity").toObject();
        const auto affinityAfter = after.take("leaderAffinity").toObject();
        const auto oldGroups = affinityBefore["groups"].toArray(), newGroups = affinityAfter["groups"].toArray();
        const auto oldRows = affinityBefore["rows"].toObject(), newRows = affinityAfter["rows"].toObject();
        auto membersText = [&](const QJsonArray &members) {
            QStringList names;for (const auto &member : members) names << className(member.toInt());
            return names.isEmpty() ? QString("None") : names.join(", ");
        };
        for (int group=0;group<qMax(oldGroups.size(),newGroups.size());++group) {
            const auto oldGroup=(group<oldGroups.size()?oldGroups[group].toObject():QJsonObject{}), newGroup=(group<newGroups.size()?newGroups[group].toObject():QJsonObject{});
            QStringList changes;
            if(oldGroup["name"]!=newGroup["name"])
                changes << transition("Name",oldGroup["name"].toString("None"),newGroup["name"].toString("None"));
            if(oldGroup["members"]!=newGroup["members"])
                changes << transition("Member classes",membersText(oldGroup["members"].toArray()),membersText(newGroup["members"].toArray()));
            add("Classes", "Combat affinity / " + newGroup["name"].toString(oldGroup["name"].toString()), changes,
                {"classes",5,-1,"section:Combat"});
        }
        auto leaders = oldRows.keys();
        for (const auto &key : newRows.keys()) if (!leaders.contains(key)) leaders << key;
        for (const auto &key : leaders) {
            QStringList bonuses;
            const auto a = oldRows[key].toArray(), b = newRows[key].toArray();
            for (int group = 0; group < qMax(oldGroups.size(),newGroups.size()); ++group) {
                const int oldValue = group < a.size() ? a[group].toInt() : 0;
                const int newValue = group < b.size() ? b[group].toInt() : 0;
                const auto oldName=(group<oldGroups.size()?oldGroups[group].toObject():QJsonObject{})["name"].toString();
                const auto newName=(group<newGroups.size()?newGroups[group].toObject():QJsonObject{})["name"].toString();
                if (oldValue != newValue || (oldValue && oldName!=newName))
                    bonuses << transition(newName.isEmpty()?oldName:newName,number(oldValue),number(newValue));
            }
            add("Classes", className(key.toInt()) + " / Leader affinity", bonuses, {"classes",key.toInt(),-1,"section:Combat"});
        }
        const auto a = before.take("gameRules").toObject(), b = after.take("gameRules").toObject();
        for (const auto &rule : GameRules::definitions()) if (a[rule.key] != b[rule.key])
            add("Game rules", rule.label, {transition(rule.label, scalar(a[rule.key]), scalar(b[rule.key]))}, {"rule", -1, -1, rule.key});
        settings(lines, before, after);
        add("Optional tools", "Settings", lines);
    }
    if (encounters_ && (reference || encounters_->modified())) {
        const auto original = Encounters::load(baseRom, int(records(Table::Classes).size()));
        for (int p = 1; p <= Encounters::poolCount; ++p) {
            QStringList lines;
            for (int slot = 0; slot < encounters_->slotsPerPool(); ++slot)
                for (int side = 0; side < 2; ++side) {
                    const int a = (slot < original.slotsPerPool() ? original.classAt(p, slot, side) : 0),
                              b = encounters_->classAt(p, slot, side);
                    if (a != b)
                        lines << transition(
                            QString("Slot %1 / member %2").arg(slot + 1).arg(side + 1),
                            className(a), className(b));
                }
            add("Neutral encounters", encounters_->label(p), lines, {"encounters", p});
        }
        for (int t = 0; t < Encounters::terrainCount; ++t) {
            QStringList lines;
            if (original.rate(t) != encounters_->rate(t))
                lines << transition("Rate", number(original.rate(t)), number(encounters_->rate(t)));
            if (original.lookup(t) != encounters_->lookup(t))
                lines << transition("Pool slot", number(original.lookup(t)),
                                    number(encounters_->lookup(t)));
            add("Neutral encounters",
                Encounters::mapTerrainName(t), lines);
        }
        const auto a = original.json(), b = encounters_->json();
        for (const auto &key : {"globalRate", "rewards", "scenarioRates", "customSquads", "persuasion"}) {
            QStringList lines;
            settings(lines, a[key], b[key]);
            add("Neutral encounters", friendly(key), lines);
        }
    }
    if (scenarios_ && (reference || scenarios_->modified())) {
        for (const auto &s : scenarios_->entries()) {
            const auto &a = reference ? reference->scenarios_->scenario(s.key) : scenarios_->original(s.key);
            if (s.json() == a.json())
                continue;
            QStringList lines;
            if (a.layout.baseLevel() != s.layout.baseLevel())
                lines << transition("Base level", number(a.layout.baseLevel()),
                                    number(s.layout.baseLevel()));
            if (a.layout.header.mid(11, 2) != s.layout.header.mid(11, 2)) {
                auto time = [](const Eset &e) {
                    return QString("%1:%2").arg(e.startHour(), 2, 10, QLatin1Char('0'))
                                          .arg(e.startMinute(), 2, 10, QLatin1Char('0'));
                };
                add("Scenarios", QString("%1 · starting time").arg(s.name),
                    {transition("Starting time", time(a.layout), time(s.layout))}, {"scenarioSettings", s.key});
            }
            for(int boss=30;boss<=31;++boss) {
                auto reward=[&](const Scenario &scenario) {
                    for(const auto &d:scenario.layout.deployments) if((u8(d,0)&127)==boss)
                        return itemName(u16(d,11),u8(d,10)==0);
                    return QString("None");
                };
                if(reward(a)!=reward(s)) add("Scenarios",s.name+(boss==30 ? " · primary completion item" : " · fallback completion item"),
                    {transition("Reward",reward(a),reward(s))},{"scenarioSettings",s.key});
            }
            auto squadLabel = [&](const Scenario &sc, int sqIdx) -> QString {
                const int sqId = sqIdx >= 0 && sqIdx < sc.layout.deployments.size()
                                     ? (u8(sc.layout.deployments[sqIdx], 0) & 127)
                                     : (sqIdx + 1);
                if (sqIdx >= 0 && sqIdx < sc.squads.size()) {
                    const auto mems = squadMembers(sc.squads[sqIdx]);
                    if (!mems.isEmpty())
                        return QString("Squad %1 · %2").arg(sqId).arg(className(mems.first().classId));
                }
                return QString("Squad %1").arg(sqId);
            };
            auto stripExportTemplateId = [](QVector<QByteArray> rows) {
                for (auto &r : rows)
                    if (r.size() >= 3)
                        put16(r, 1, 0);
                return rows;
            };
            const auto aDeps = stripExportTemplateId(a.layout.deployments);
            const auto sDeps = stripExportTemplateId(s.layout.deployments);
            for (int i = 0; i < std::max(s.squads.size(), a.squads.size()); ++i) {
                const QString lbl = squadLabel(i < s.squads.size() ? s : a, i);
                if (i >= a.squads.size())
                    lines << QString("Added %1.").arg(lbl);
                else if (i >= s.squads.size())
                    lines << QString("Removed %1.").arg(lbl);
                else if (a.squads[i] != s.squads[i])
                    lines << QString("Updated %1 roster.").arg(lbl);
            }
            for (int i = 0; i < std::max(sDeps.size(), aDeps.size()); ++i) {
                const QString lbl = squadLabel(i < sDeps.size() ? s : a, i);
                if (i >= aDeps.size())
                    lines << QString("Added %1 deployment.").arg(lbl);
                else if (i >= sDeps.size())
                    lines << QString("Removed %1 deployment.").arg(lbl);
                else if (aDeps[i] != sDeps[i])
                    lines << QString("Updated %1 orders / placement.").arg(lbl);
            }
            for (int i = 0; i < std::max(s.layout.nodes.size(), a.layout.nodes.size()); ++i) {
                const int nodeId = 4 + i;
                if (i >= a.layout.nodes.size())
                    lines << QString("Added Node %1.").arg(nodeId);
                else if (i >= s.layout.nodes.size())
                    lines << QString("Removed Node %1.").arg(nodeId);
                else if (a.layout.nodes[i] != s.layout.nodes[i])
                    lines << QString("Updated Node %1.").arg(nodeId);
            }
            lines << rowChanges(a.layout.conditions, s.layout.conditions, "condition");
            if (lines.isEmpty() && a.layout.header.mid(11,2) == s.layout.header.mid(11,2))
                lines << "Updated scenario layout.";
            for(int squad=0;squad<s.squads.size();++squad) {
                if(squad<a.squads.size() && s.squads[squad]==a.squads[squad]) continue;
                const auto after=squadMembers(s.squads[squad]);
                const auto before=squad<a.squads.size() ? squadMembers(a.squads[squad]) : QVector<CustomMember>{};
                QStringList members;
                for(int m=0;m<std::max(before.size(),after.size());++m) {
                    auto describe=[&](const QVector<CustomMember> &values) {
                        if(m>=values.size()) return QString("None");
                        const auto &v=values[m];
                        return QString("%1, level offset %2, formation cell %3, %4 / %5")
                            .arg(className(v.classId)).arg(v.levelOffset).arg(v.cell+1).arg(itemName(v.equipment[0]),itemName(v.equipment[1]));
                    };
                    if(describe(before)!=describe(after)) members<<transition(QString("Member %1").arg(m+1),describe(before),describe(after));
                }
                add("Scenarios",QString("%1 · %2").arg(s.name, squadLabel(s, squad)),members,{"scenarios",s.key,squad});
            }
            add("Scenarios", QString("%1 (key %2)").arg(s.name).arg(s.key), lines, {"scenarios", s.key});
        }
    }
    if (!rom_.revision() && customMusic_ && (reference || customMusic_->modified())) {
        const auto before = reference && reference->customMusic_
                                ? reference->customMusic_->tracks()
                                : CustomMusicLibrary::load(baseRom).tracks();
        const auto &after = customMusic_->tracks();
        if (before != after) {
            QSet<int> slotsSet;
            for (auto it = before.cbegin(); it != before.cend(); ++it) slotsSet.insert(it.key());
            for (auto it = after.cbegin(); it != after.cend(); ++it) slotsSet.insert(it.key());
            auto sorted = slotsSet.values();
            std::sort(sorted.begin(), sorted.end());
            for (int slot : sorted) {
                const bool had = before.contains(slot), has = after.contains(slot);
                if (had && has && before.value(slot) == after.value(slot))
                    continue;
                QStringList lines;
                if (!had && has)
                    lines << QString("Added custom track (%1, %2 KB)")
                                 .arg(after[slot].kind == CustomTrackKind::VadpcmStream ? "VADPCM Stream" : "MIDI")
                                 .arg((after[slot].payload.size() + 1023) / 1024);
                else if (had && !has)
                    lines << "Removed custom track";
                else
                    lines << "Updated custom track audio or settings";
                add("Audio", QString("Track %1 · %2").arg(slot, 2, 10, QChar('0')).arg(has ? after[slot].name : before[slot].name),
                    lines, {"audio", slot});
            }
        }
    }
    if (!rom_.revision() && portalSpawner_ && (reference || portalSpawner_->modified())) {
        const auto before = reference && reference->portalSpawner_
                                ? reference->portalSpawner_->portals()
                                : PortalSpawner::load(baseRom).portals();
        const auto &after = portalSpawner_->portals();
        if (before != after) {
            QSet<int> keys;
            for (const auto &p : before)
                keys.insert(p.scenarioKey);
            for (const auto &p : after)
                keys.insert(p.scenarioKey);
            auto sorted = keys.values();
            std::sort(sorted.begin(), sorted.end());
            for (int key : sorted) {
                QVector<ScenarioPortal> oldList, newList;
                int firstGlobal = -1;
                for (const auto &p : before)
                    if (p.scenarioKey == key)
                        oldList.append(p);
                for (int i = 0; i < after.size(); ++i)
                    if (after[i].scenarioKey == key) {
                        if (firstGlobal < 0)
                            firstGlobal = i;
                        newList.append(after[i]);
                    }
                if (oldList == newList)
                    continue;
                QStringList lines;
                if (oldList.size() != newList.size())
                    lines << transition("Portals", number(int(oldList.size())),
                                        number(int(newList.size())));
                for (int i = 0; i < newList.size(); ++i) {
                    const auto &p = newList[i];
                    lines << QString("%1 at (%2, %3) · %4 wave%5")
                                 .arg(p.name.isEmpty() ? QString("Portal %1").arg(i + 1) : p.name)
                                 .arg(p.mapX)
                                 .arg(p.mapZ)
                                 .arg(p.waves.size())
                                 .arg(p.waves.size() == 1 ? "" : "s");
                }
                if (newList.isEmpty())
                    lines << "All portals removed from this scenario.";
                const QString scName =
                    scenarios_ && scenarios_->entries().contains(key)
                        ? scenarios_->scenario(key).name
                        : (key == 54 ? QStringLiteral("Mount Keryoleth Phase 2 (Danika Portals)")
                                     : QString("Scenario %1").arg(key));
                add("Portal spawners", QString("%1 (key %2)").arg(scName).arg(key), lines,
                    {"map", key, firstGlobal, "portal"});
            }
        }
    }
    if (campaignMap_ && (reference || campaignMap_->changedNodes())) {
        CampaignMap original(baseRom);
        if(original.backgroundBytes()!=campaignMap_->backgroundBytes())
            add("World Map","Map artwork",{"Replaced 512 × 320 background"},{"campaignNode",6});
        for(int id:campaignMap_->iconIds())if(original.iconCatalog().value(QString::number(id))!=campaignMap_->iconCatalog().value(QString::number(id)))
            add("World Map",campaignMap_->iconName(id),{original.iconIds().contains(id)?"Edited location icon":"Added location icon"},{"campaignNode",6});
        for(int id=1;id<=CampaignMap::nodeCount;++id) {
            QStringList changes;
            if(original.position(id)!=campaignMap_->position(id))changes<<QString("Position: %1, %2 → %3, %4").arg(original.position(id).x()).arg(original.position(id).y()).arg(campaignMap_->position(id).x()).arg(campaignMap_->position(id).y());
            if(original.name(id)!=campaignMap_->name(id))changes<<transition("Location name",original.name(id),campaignMap_->name(id));
            if(original.icon(id)!=campaignMap_->icon(id))changes<<transition("Location icon",original.iconName(original.icon(id)),campaignMap_->iconName(campaignMap_->icon(id)));
            if(!changes.isEmpty())add("World Map",QString("Map location %1 · %2").arg(id).arg(campaignMap_->name(id)),changes,{"campaignNode",id});
        }
        for(int id=1;id<=campaignMap_->totalRoads();++id) {
            const auto ends=campaignMap_->road(id);
            if(id>original.totalRoads()) {
                if(ends.first)add("World Map",QString("New connection %1").arg(id),
                    {QString("%1 — %2").arg(campaignMap_->name(ends.first),campaignMap_->name(ends.second))},{"campaignNode",ends.first});
                continue;
            }
            QStringList changes;
            if(original.road(id)!=ends)changes<<(!ends.first?QString("Removed connection"):
                QString("Endpoints: %1–%2 → %3–%4").arg(original.road(id).first).arg(original.road(id).second).arg(ends.first).arg(ends.second));
            if(ends.first && original.roadWaypoints(id)!=campaignMap_->roadWaypoints(id))changes<<"Road shape changed";
            if(!changes.isEmpty())add("World Map",QString("Road %1").arg(id),changes,{"campaignNode",ends.first});
        }
    }
    if (world_ && (reference || world_->modified())) {
        const auto original = ScenarioWorld::load(baseRom);
        for (int id = 1; id <= ScenarioWorld::townCount; ++id) {
            const auto a = original.town(id), b = world_->town(id);
            if (a == b) continue;
            QStringList lines;
            if (original.townName(id) != world_->townName(id))
                lines << transition("Name", quoted(original.townName(id)), quoted(world_->townName(id)));
            for (const auto &field : {qMakePair(QString("Population"), 22),
                                      qMakePair(QString("Morale / objective"), 24),
                                      qMakePair(QString("Facilities"), 25),
                                      qMakePair(QString("Stronghold type"), 26),
                                      qMakePair(QString("Shop"), 27)}) {
                const int old = field.second == 22 ? u16(a, 22) : u8(a, field.second);
                const int value = field.second == 22 ? u16(b, 22) : u8(b, field.second);
                if (old != value) lines << transition(field.first, number(old), number(value));
            }
            add("Sites and treasures", world_->townName(id) + QString(" (site %1)").arg(id),
                lines, {"town", id});
        }
        const auto rows = world_->json()["scenarios"].toObject();
        for (auto it = rows.begin(); it != rows.end(); ++it) {
            const int key = it.key().toInt();
            const auto &a = reference ? reference->world_->scenario(key) : world_->original(key);
            const auto &b = world_->scenario(key);
            QStringList lines;
            if (a.sites != b.sites)
                lines << "Updated site allegiance.";
            if (a.treasures != b.treasures)
                lines << transition("Treasure entries",
                                    number(ScenarioWorld::treasureCount(a.treasures)),
                                    number(ScenarioWorld::treasureCount(b.treasures)))
                      << "Updated treasure placement or contents.";
            add("Sites and treasures", "Scenario key " + it.key(), lines, {"map", key});
        }
    }
    if(!reference && mapEdits_ && mapEdits_->modified()){
        const auto maps=mapEdits_->json()["maps"].toObject();
        for(auto it=maps.begin();it!=maps.end();++it){
            const auto row=it->toObject();const auto paint=QByteArray::fromBase64(row["paint"].toString().toLatin1());int cells=0;for(unsigned char c:paint)cells+=c!=255;
            QStringList lines{QString("Painted %1 terrain cells; moved %2 towns or strongholds. "
                                      "Shared missions use the same map.")
                                  .arg(cells)
                                  .arg(row["sites"].toObject().size())};
            if (!row["city"].toArray().isEmpty())
                lines << QString("Placed %1 city scenery pieces.").arg(row["city"].toArray().size());
            if (row.contains("boundary")) {
                const auto edge = row["boundary"].toArray();
                lines << QString("Playable boundary: left %1, top %2, right %3, bottom %4.")
                             .arg(edge[0].toInt())
                             .arg(edge[1].toInt())
                             .arg(edge[2].toInt())
                             .arg(edge[3].toInt());
            }
            add("Maps", "Battlefield " + it.key(), lines, {"battlefield", it.key().toInt()});
        }
    }
    if (scenePrograms_ && (reference || scenePrograms_->modified())) {
        if (!reference) for (auto it = scenePrograms_->plan().begin(); it != scenePrograms_->plan().end(); ++it) {
            const auto before = scenePrograms_->resource(it.key()).program.commands.size();
            const auto after = scenePrograms_->program(it.key()).commands.size();
            add("Cutscenes",
                "Scene " + QString::number(it.key(), 16).rightJustified(8, '0').toUpper(),
                {transition("Commands", number(int(before)), number(int(after))),
                 "Updated scene commands."}, {"scene", int(it.key())});
        }
        const auto original = ScenePrograms::load(baseRom).authoredScenes();
        auto ids = original.keys();
        for (const auto &id : scenePrograms_->authoredScenes().keys())
            if (!ids.contains(id))
                ids << id;
        for (const auto &id : ids) {
            const auto &current = scenePrograms_->authoredScenes();
            if (!original.contains(id))
                add("Cutscenes", current[id].name,
                    {QString("Added scene with %1 commands.")
                         .arg(current[id].current.commands.size())}, {"scene", -1, -1, id});
            else if (!current.contains(id))
                add("Cutscenes", original[id].name, {"Removed authored scene."});
            else {
                QStringList lines;
                if (original[id].name != current[id].name)
                    lines << transition("Name", quoted(original[id].name),
                                        quoted(current[id].name));
                if (original[id].current.source != current[id].current.source)
                    lines << "Updated scene commands.";
                add("Cutscenes", current[id].name, lines, {"scene", -1, -1, id});
            }
        }
    }
    if (sceneEvents_ && (reference || sceneEvents_->modified())) {
        const auto original = SceneEvents::load(baseRom);
        for (const auto &site : SceneEvents::sites())
            if (original.target(site.id) != sceneEvents_->target(site.id))
                add("Cutscene events", site.mission + " · " + site.name + " / " + site.role,
                    {transition("Scene selector", number(original.target(site.id)),
                                number(sceneEvents_->target(site.id)))});
        auto rows = SceneEvents::flagRows(sceneEvents_->flagEdits());
        rows.unite(SceneEvents::flagRows(original.flagEdits()));
        for (int row : rows) {
            const auto before = original.flagEdits()[QString::number(row)].toObject();
            const auto after = sceneEvents_->flagEdits()[QString::number(row)].toObject();
            if(before["trees"]!=after["trees"])add("Storyline",EventScript::rowName(row)+" · custom event trees",{"Created, edited or removed event logic."},{"story-event",row});
            if(before["triggers"]!=after["triggers"])add("Storyline",EventScript::rowName(row)+" · WHEN triggers",{"Changed when an existing event runs."},{"story-event",row});
            const auto oldOperands=before["operands"].toObject(),newOperands=after["operands"].toObject();
            if(oldOperands!=newOperands) {
                const auto retail=SceneEvents::retailRow(baseRom,row);
                const auto oldBytes=SceneEvents::flagRow(retail,row,original.flagEdits());
                const auto newBytes=SceneEvents::flagRow(retail,row,sceneEvents_->flagEdits());
                auto keys=oldOperands.keys();for(const auto &key:newOperands.keys())if(!keys.contains(key))keys<<key;
                for(const auto &key:keys){
                    const bool comparison=key.startsWith("comparison:");
                    const int at=comparison?key.mid(11).toInt():key.toInt();
                    const int oldValue=comparison?u8(oldBytes,at)>>4:u8(oldBytes,at+1);
                    const int newValue=comparison?u8(newBytes,at)>>4:u8(newBytes,at+1);
                    if(oldValue==newValue)continue;
                    const QMap<int,QString> relations{{10,"="},{11,"≠"},{12,">"},{13,"<"},{14,"≥"},{15,"≤"}};
                    add("Event instructions",QString("%1 · @%2").arg(EventScript::rowName(row)).arg(at,4,16,QChar('0')),
                        {comparison?QString("Comparison: %1 → %2").arg(relations.value(oldValue),relations.value(newValue)):
                            QString("Instruction value: %1 → %2").arg(oldValue).arg(newValue)},
                        {"story-event",row,at});
                }
            }
            if(row==0) {
                auto nodes=before.keys();for(const auto &id:after.keys())if(!nodes.contains(id))nodes<<id;
                for(const auto &id:nodes) {
                    if(id=="operands"||id=="replace"||before[id]==after[id])continue;
                    if(id=="customFlags") {
                        QMap<int,QJsonObject> oldMap,newMap;
                        for(const auto &v:before[id].toArray()){const auto o=v.toObject();oldMap[o["id"].toInt()]=o;}
                        for(const auto &v:after[id].toArray()){const auto o=v.toObject();newMap[o["id"].toInt()]=o;}
                        auto fids=oldMap.keys();for(int fid:newMap.keys())if(!fids.contains(fid))fids<<fid;
                        std::sort(fids.begin(),fids.end());
                        for(int fid:fids){
                            const auto o=oldMap.value(fid),n=newMap.value(fid);
                            if(o==n)continue;
                            const bool wasActive=!o.isEmpty()&&!o["deleted"].toBool();
                            const bool isActive=!n.isEmpty()&&!n["deleted"].toBool();
                            const QString label=isActive?n["name"].toString():o["name"].toString();
                            QStringList details;
                            if(!wasActive&&isActive)
                                details<<QString("Created custom story flag %1 (%2)%3.").arg(fid).arg(label,n["initialValue"].toBool()?" [starts ON at New Game]":"");
                            else if(wasActive&&!isActive)
                                details<<QString("Deleted custom story flag %1 (%2).").arg(fid).arg(label);
                            else {
                                if(o["name"].toString()!=n["name"].toString())
                                    details<<QString("Renamed custom story flag %1: %2 → %3.").arg(fid).arg(o["name"].toString(),n["name"].toString());
                                if(o["initialValue"].toBool()!=n["initialValue"].toBool())
                                    details<<QString("Starts ON at New Game: %1 → %2.").arg(o["initialValue"].toBool()?"ON":"OFF",n["initialValue"].toBool()?"ON":"OFF");
                            }
                            add("Story flags",QString("Flag %1 (%2)").arg(fid).arg(label),details,{"story-flag",fid});
                        }
                        continue;
                    }
                    if(id=="flagNotes") {
                        const auto oNotes=before[id].toObject(),nNotes=after[id].toObject();
                        auto fids=oNotes.keys();for(const auto &k:nNotes.keys())if(!fids.contains(k))fids<<k;
                        for(const auto &k:fids)if(oNotes[k]!=nNotes[k])
                            add("Story flags",QString("Flag %1 note").arg(k),{QString("Note: %1 → %2").arg(oNotes[k].toString("(none)"),nNotes[k].toString("(none)"))},{"story-flag",k.toInt()});
                        continue;
                    }
                    if(id=="replaceNodes") {
                        const auto oRep=before[id].toObject(),nRep=after[id].toObject();
                        auto nids=oRep.keys();for(const auto &k:nRep.keys())if(!nids.contains(k))nids<<k;
                        for(const auto &k:nids)if(oRep[k].toBool()!=nRep[k].toBool())
                            add("Storyline",QString("Map location %1 entry rules").arg(k),
                                {nRep[k].toBool()?"Replaced built-in arrival rules with custom branches only.":"Restored built-in arrival rule fallback."},
                                {"campaignNode",k.toInt()});
                        continue;
                    }
                    const bool replaced = after["replaceNodes"].toObject()[id].toBool();
                    add("Storyline",QString("Map location %1 entry rules").arg(id),
                        {replaced?"Updated custom branches (built-in fallback disabled).":"Updated custom branches; unmatched conditions retain the original rules."},
                        {"campaignNode",id.toInt()});
                }
                continue;
            }
            const auto retail=SceneEvents::retailRow(baseRom,row);
            QMap<int,EventStep> controls,branches;
            try { controls=EventScript::flagSteps(retail);branches=EventScript::branchSteps(retail); }catch(const Error &){}
            auto offsets = before.keys();
            for (const auto &offset : after.keys()) if (!offsets.contains(offset)) offsets << offset;
            for (const auto &offset : offsets)
                if (offset!="operands"&&offset!="trees"&&offset!="triggers"&&before[offset] != after[offset]) {
                    if(offset=="unlockNodes") {add("Storyline",QString("Event row %1 · map location unlocks").arg(row),{"Updated map locations unlocked on mission completion."},{"scenario-event",row});continue;}
                    if(offset=="skips") {
                        const int beforeCount = before[offset].toObject().size();
                        const int afterCount = after[offset].toObject().size();
                        add("Scenario events",QString("Event row %1 · skipped steps").arg(row),
                            {QString("Skipped built-in steps: %1 → %2").arg(beforeCount).arg(afterCount)},
                            {"scenario-event",row});
                        continue;
                    }
                    const auto step = controls.value(offset.toInt());
                    auto describe = [&](const QJsonObject &edits) {
                        const auto edit = edits[offset].toObject();
                        QString result;
                        if(controls.contains(offset.toInt())) {
                            const int flag = edit.contains("flag") ? edit["flag"].toInt() : step.flag;
                            const bool value = edit.contains("value") ? edit["value"].toBool() : step.value;
                            result=QString("%1 %2%3").arg(step.check ? "Check" : value ? "Set" : "Clear",
                                EventScript::flagName(flag), step.check ? value ? " is ON" : " is OFF" : "");
                        }
                        if(branches.contains(offset.toInt()))result+=QString(" → @%1").arg(edit.contains("target")?edit["target"].toInt():branches[offset.toInt()].target,4,16,QChar('0'));
                        return result;
                    };
                    add("Scenario events", QString("Event row %1 · instruction @%2").arg(row).arg(offset.toInt(), 4, 16, QChar('0')),
                        {describe(before) + " → " + describe(after)}, {"scenario-event", row, offset.toInt()});
                }
        }
    }
    if (!reference && dialogues_ && dialogues_->modified()) {
        const auto archives = dialogues_->json()["archives"].toObject();
        for (auto it = archives.begin(); it != archives.end(); ++it) {
            const int identity = it.key().toInt(), archive = identity & 65535;
            const auto table =
                identity & 65536 ? Dialogues::Table::Alternate : Dialogues::Table::Primary;
            const QString prefix = QString("%1 archive %2")
                                       .arg(identity & 65536 ? "Alternate" : "Primary")
                                       .arg(archive);
            const auto edits = it.value().toObject()["entries"].toObject();
            for (auto entry = edits.begin(); entry != edits.end(); ++entry)
                add("Dialogue", prefix + " / entry " + entry.key(),
                    { "Updated dialogue text and controls." }, {"dialogue", identity, entry.key().toInt()});
            const auto added = it.value().toObject()["added"].toArray();
            const int first = dialogues_->original(table, archive).entryCount();
            for (int i = 0; i < added.size(); ++i)
                add("Dialogue", prefix + QString(" / entry %1").arg(first + i),
                    { "Added dialogue entry." }, {"dialogue", identity, first+i});
        }
    }
    if (!reference && categoryIcons_ && categoryIcons_->modified())
        add("UI and Icons", "Class category icons",
            {"Edited icon artwork, custom icons or family tab assignments."});
    if (!reference && icons_ && icons_->modified())
        for (const auto &id : icons_->json()["icons"].toObject().keys())
            add("Item icons", itemName(id.toInt() & 0x1ff, (id.toInt() & 0x200) != 0),
                {"Edited icon pixels."}, {"icon", id.toInt()});
    if (!reference && avatars_ && avatars_->modified())
        for (const auto &value : avatars_->json()["portraits"].toArray()) {
            const auto row = value.toObject();
            add("Portraits", className(row["classId"].toInt()),
                {QString("Edited portrait %1.").arg(row["selector"].toInt() + 1)}, {"portrait", row["classId"].toInt(), row["selector"].toInt()});
        }
    if (!reference && army_ && army_->modified()) {
        for (int atlas = 0; atlas < ArmyArtwork::specs().size(); ++atlas)
            for (int model = 0; model < ArmyArtwork::specs()[atlas].capacity; ++model)
                if (army_->modified(atlas, model))
                    add("Army sprites",
                        ArmyArtwork::specs()[atlas].label + QString(" / model %1").arg(model),
                        {"Edited sprite pixels."}, {"army", atlas, model});
        for (auto it = army_->routes().begin(); it != army_->routes().end(); ++it)
            add("Army sprites", className(it.key()),
                {QString("Assigned lane %1, model %2.").arg(it->lane).arg(it->model)}, {"armyClass", it.key()});
    }
    if (!reference && combat_ && combat_->modified()) {
        const auto bindings = combat_->json()["bindings"].toObject();
        for (auto it = bindings.begin(); it != bindings.end(); ++it)
            for (const auto &child : it.value().toObject()["children"].toObject().keys())
                add("Combat sprites", QString("Sprite %1 / child %2").arg(it.key(), child),
                    {"Edited sprite color or opacity."}, {"combatSprite", -1, child.toInt(), it.key()});
    }
    if (animationRoutes_ && (reference || animationRoutes_->modified())) {
        const auto original = AnimationRoutes::load(baseRom);
        const auto baseline =
            animationSequences_ ? animationSequences_->baseRoutes(original) : original;
        for (int id = 0; id < animationRoutes_->rowCount(); ++id)
            if ((reference || animationRoutes_->edits().contains(id)) &&
                (id >= baseline.rowCount() || animationRoutes_->entry(id) != baseline.entry(id)))
                add("Animation assignments", className(id),
                    {"Updated body routes, speeds, attack selectors or visual policies."}, {"animation", id});
    }
    if (animationOverrides_ && (reference || animationOverrides_->modified())) {
        const auto originalRoutes = AnimationRoutes::load(baseRom);
        const auto original = AnimationOverrides::load(baseRom, ClassData::load(baseRom), originalRoutes);
        QStringList lines;
        settings(lines, original.entries(), animationOverrides_->entries(), "Attack override");
        add("Animation assignments", "Normal / Blocked attacks", lines);
    }
    if (animationSequences_ && (reference || animationSequences_->modified())) {
        const auto original = AnimationSequences::load(baseRom).json()["groups"].toArray();
        const auto current = animationSequences_->json()["groups"].toArray();
        QMap<int, QJsonObject> before, after;
        for (const auto &row : original) {
            const auto o = row.toObject();
            before[o["classId"].toInt() * 4 + o["bodyFlags"].toInt()] = o;
        }
        for (const auto &row : current) {
            const auto o = row.toObject();
            after[o["classId"].toInt() * 4 + o["bodyFlags"].toInt()] = o;
        }
        auto keys = before.keys();
        for (int key : after.keys())
            if (!keys.contains(key))
                keys << key;
        for (int key : keys)
            if (before.value(key) != after.value(key))
                add("Private animations", className(key / 4) + QString(" / body %1").arg(key % 4),
                    {before.contains(key) ? after.contains(key)
                                                ? "Updated private sequence, frames or artwork."
                                                : "Removed private animation."
                                          : "Created private animation."}, {"combatAnimation", key / 4, key % 4});
    }
    if(training_) for(int i=0;i<training_->entries().size();++i) {
        const auto &row=training_->entries()[i];
        auto before=training_->original(i);
        if(reference) for(const auto &candidate:reference->training_->entries())
            if(candidate.node==row.node && candidate.slot==row.slot) {before=candidate;break;}
        if(row.json()==before.json()) continue;
        QStringList lines;
        if(row.price!=before.price) lines<<transition("Price factor",number(before.price),number(row.price));
        const auto oldMembers=squadMembers(before.squad),newMembers=squadMembers(row.squad);
        for(int m=0;m<std::max(oldMembers.size(),newMembers.size());++m) {
            auto describe=[&](const QVector<CustomMember> &members) {
                if(m>=members.size()) return QString("None");
                const auto &v=members[m];
                return QString("%1, level offset %2, cell %3, equipment %4 / %5").arg(className(v.classId)).arg(v.levelOffset).arg(v.cell+1).arg(v.equipment[0]).arg(v.equipment[1]);
            };
            if(describe(oldMembers)!=describe(newMembers)) lines<<transition(QString("Member %1").arg(m+1),describe(oldMembers),describe(newMembers));
        }
        add("Training",row.name+QString(" / opponent %1").arg(row.slot+1),lines,{"training",row.node,row.slot});
    }
    if (graduationOath_ && graduationOath_->available()) {
        const auto before = reference && reference->graduationOath_ ? reference->graduationOath_->json() : QJsonObject{};
        const auto after = graduationOath_->json();
        if (before != after) {
            QStringList lines;
            if (graduationOath_->optionsModified() || graduationOath_->sceneOrDialogueModified() ||
                before["questions"] != after["questions"])
                lines << QString("Updated graduation oath questions, choice words, or archetype weights (%1 question(s)).")
                             .arg(graduationOath_->questionCount());
            if (graduationOath_->archetypesModified())
                lines << QString("Configured %1 graduation archetypes.").arg(graduationOath_->archetypeCount());
            if (graduationOath_->giftsModified())
                lines << "Updated graduation ceremony gift equipment rewards.";
            if (graduationOath_->statOffsetsModified())
                lines << "Updated archetype stat bonus offsets (HP, STR, VIT, INT, MEN, AGI, DEX, LUCK).";
            if (graduationOath_->squadsModified() || before["customTemplates"] != after["customTemplates"] ||
                before["magnusSlot"] != after["magnusSlot"] || before["extraStartingSquads"] != after["extraStartingSquads"])
                lines << QString("Updated starting squads or custom recruitment templates (%1 extra starting squad(s), %2 custom template(s)).")
                             .arg(graduationOath_->extraStartingSquads().size())
                             .arg(graduationOath_->customTemplates().size());
            add("Story and campaign", "Graduation oath, gifts & starting squads", lines, {"story-event", 1});
        }
    }
    if (reference) {
        const auto &old = *reference;
        auto art = [&](const QString &area, const QString &subject, const QByteArray &a, const QByteArray &b, EditLocation target) {
            if (a != b) add(area, subject, {a.isEmpty() ? "Added artwork." : "Replaced artwork; open this entry to inspect its pixels."}, target);
        };
        for (int id : categoryIcons_->iconIds())
            art("UI and Icons", categoryIcons_->label(id), old.categoryIcons_->iconIds().contains(id) ? old.categoryIcons_->indices(id) : QByteArray{}, categoryIcons_->indices(id), {"categoryIcon", id});
        QStringList categories;
        const auto oldCategories=old.categoryIcons_->json(), newCategories=categoryIcons_->json();
        settings(categories,oldCategories["families"],newCategories["families"],"Family icon");
        add("UI and Icons","Family tab assignments",categories);
        for(int pack=0;pack<2;++pack) for(int id=1;id<=(pack ? IconArtwork::specs()[1].count : icons_->equipmentCount());++id) {
            const int key=id|(pack ? 0x200 : 0);
            art("Item icons",itemName(id,pack),!pack && id>old.icons_->equipmentCount() ? QByteArray{} : old.icons_->words(key),icons_->words(key),{"icon",key});
        }
        const auto classes=classData(), oldClasses=old.classData();
        for(int id=0;id<classes.entries().size();++id) for(int selector=0;selector<2;++selector)
            art("Portraits",className(id)+QString(" / portrait %1").arg(selector+1),id<oldClasses.entries().size() ? old.avatars_->words(oldClasses,id,selector) : QByteArray{},avatars_->words(classes,id,selector),{"portrait",id,selector});
        for(int atlas=0;atlas<ArmyArtwork::specs().size();++atlas) for(int model=0;model<ArmyArtwork::specs()[atlas].capacity;++model) if(army_->present(atlas,model))
            art("Army sprites",ArmyArtwork::specs()[atlas].label+QString(" / model %1").arg(model),old.army_->present(atlas,model) ? old.army_->indices(atlas,model) : QByteArray{},army_->indices(atlas,model),{"army",atlas,model});
        for(int id=0;id<classes.entries().size();++id) {
            const auto &b=classes.entries()[id];
            if(id<oldClasses.entries().size()) {
                const auto &a=oldClasses.entries()[id];
                if(ArmyArtwork::classLane(a)!=ArmyArtwork::classLane(b) || ArmyArtwork::classModel(a)!=ArmyArtwork::classModel(b))
                    add("Army sprites",className(id),{transition("Sprite",QString("lane %1, model %2").arg(ArmyArtwork::classLane(a)).arg(ArmyArtwork::classModel(a)),QString("lane %1, model %2").arg(ArmyArtwork::classLane(b)).arg(ArmyArtwork::classModel(b)))},{"armyClass",id});
            }
        }
        const auto editedBindings=combat_->json()["bindings"].toObject();
        for(const auto &binding:combat_->bindings()) {
            const bool present=old.combat_->bindings().contains(binding.id);
            // Some native members are not editable SpriteObjects. Compare their decoded
            // bytes first, so unchanged opaque members never fail the review.
            auto raw = [](const Rom &rom, quint32 key) {
                const auto stored=fieldResource(rom,key); const auto size=u32(stored,0);
                if(size>16*1024*1024) throw Error("Sprite comparison exceeds its decode budget");
                return decodeLzss(stored.mid(4),size);
            };
            const bool edited=editedBindings.contains(binding.id);
            if(present && !edited && binding.palette==old.combat_->binding(binding.id).palette &&
               raw(rom_,binding.resourceKey)==raw(baseRom,old.combat_->binding(binding.id).resourceKey)) continue;
            const auto current=combat_->current(binding.id);
            const auto prior=present ? old.combat_->current(binding.id) : SpriteObject{};
            if(present && current.source()==prior.source() && binding.palette==old.combat_->binding(binding.id).palette) continue;
            const auto count=present ? prior.children().size() : 0;
            for(int child=0;child<current.children().size();++child) {
                const auto image=combat_->image(binding.id,child);
                if(child>=count || image!=old.combat_->image(binding.id,child))
                    add("Combat sprites",QString("Sprite %1 / child %2").arg(binding.id).arg(child),{"Replaced sprite artwork."},{"combatSprite",-1,child,binding.id});
            }
        }
        QSet<int> maps;
        for(const auto &scenario:scenarios_->entries()) {
            const int key=scenario.key, modelId=u8(MissionTables::row(rom_, MissionTables::Scenario, key), 3);
            if(key==54 || modelId<4 || modelId>44) continue;
            const auto &src=mapEdits_->source(key);
            if(maps.contains(src.modelId)) continue; maps.insert(src.modelId);
            const auto model=mapEdits_->model(key), original=old.mapEdits_->model(key);
            const auto terrain=mapEdits_->fineTerrain(key), oldTerrain=old.mapEdits_->fineTerrain(key);
            QStringList lines; int changed=0;
            for(int i=0;i<std::min(terrain.size(),oldTerrain.size());++i) changed+=terrain[i]!=oldTerrain[i];
            if(changed) lines<<QString("Terrain: %1 cells differ from the comparison map.").arg(changed);
            if(model!=original) lines<<"Updated mountain shape, terrain artwork or scenery.";
            if(mapEdits_->points(key)!=old.mapEdits_->points(key)) lines<<"Moved town or stronghold positions.";
            if(mapEdits_->boundary(key)!=old.mapEdits_->boundary(key)) lines<<"Changed playable boundary.";
            add("Maps",QString("Battlefield %1").arg(src.modelId),lines,{"map",key});
        }
        for(const auto &scene:scenePrograms_->original().entries()) {
            quint32 oldKey=scene.key;
            if(!scene.selectors.isEmpty()) {
                const int selector=scene.selectors.first();
                const auto &directory=old.scenePrograms_->original().selectors();
                if(selector<directory.size()) oldKey=directory[selector];
            }
            if(!old.scenePrograms_->original().entries().contains(oldKey)) continue;
            const auto a=old.scenePrograms_->program(oldKey), b=scenePrograms_->program(scene.key);
            if(a.source!=b.source) add("Cutscenes",scenePrograms_->displayName(scene.key),
                {transition("Commands",number(a.commands.size()),number(b.commands.size())),"Updated scene commands."},{"scene",int(scene.key)});
        }
        for(auto table:{Dialogues::Table::Primary,Dialogues::Table::Alternate}) {
            const auto a=DialogueArchive::directory(baseRom,table), b=DialogueArchive::directory(rom_,table);
            for(int archive=0;archive<b.size();++archive) {
                if(!b[archive] || b[archive]>=0x10000000 || b[archive]%2) continue;
                const int before=archive<a.size() && a[archive] && a[archive]<0x10000000 && !(a[archive]%2) ? old.dialogues_->entryCount(table,archive) : 0;
                for(int entry=0;entry<dialogues_->entryCount(table,archive);++entry) {
                    const auto text=dialogues_->entry(table,archive,entry), original=entry<before ? old.dialogues_->entry(table,archive,entry) : QByteArray{};
                    if(entry>=before || text!=original) add("Dialogue",QString("%1 archive %2 / entry %3").arg(table==Dialogues::Table::Primary ? "Primary" : "Alternate").arg(archive).arg(entry),
                        {transition("Text",quoted(decodeText(original)),quoted(decodeText(text)))},{"dialogue",int(Dialogues::identity(table,archive)),entry});
                }
            }
        }
    }
    for (const auto &asset : sprites_.assets())
        add("Sprite library", asset.name,
            {QString("%1 × %2; %3 frames. Project asset; game assignments are listed separately.")
                 .arg(asset.size.width())
                 .arg(asset.size.height())
                 .arg(asset.frames.size())}, {"sprites", -1, -1, asset.id});
    for (const auto &section : pendingLegacySections())
        add("Imported project data", friendly(section),
            {"Retained browser data awaiting native conversion; not a verified ROM edit."});
    QSet<QString> listedBatches;
    for (const auto &v : agentEditRows(*this)) {
        const auto r = v.toObject();
        QStringList lines{r["description"].toString(), r["status"].toString() + " · " +
                              r["source"].toString() + " · " + r["time"].toString()};
        const auto batch = r["batch"].toString();
        if (!r["actions"].toArray().isEmpty() && !listedBatches.contains(batch)) {
            for (const auto &action : r["actions"].toArray())
                lines << action.toString();
            listedBatches.insert(batch);
        }
        add("CLI edits", r["subject"].toString(), lines, {"agents"});
    }
    return report;
}
} // namespace lordly
