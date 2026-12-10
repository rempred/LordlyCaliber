#include "engine/cursor_boundary.h"
#include "engine/project.h"
#include "engine/project_archive.h"
#include "engine/agent_activity.h"
#include "rebuild/user_patches.h"
#include "engine/rom_writer.h"
#include "engine/movement_runtime.h"
#include "engine/new_campaign.h"
#include "engine/deleted_content.h"
#include "engine/effect_resources.h"
#include "engine/capacity_placement.h"
#include "engine/body_selection.h"
#include "engine/pose_runtime.h"
#include "engine/body_visual_policy.h"
#include "engine/scene_import.h"
#include "engine/scenario_battlefields.h"
#include "engine/battlefield_clone.h"
#include "engine/mission_battlefield.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QVersionNumber>
#include <QtConcurrent>
#include <QtZlib/zlib.h>
#include <cmath>
#include <exception>
#include <functional>
#include <limits>
#include <mutex>
#include <tuple>
#include <vector>

namespace lordly {
bool Project::expandedArmies() const {
    if(runtimeRom_ && CapacityPlacement::read(*runtimeRom_))return true;
    if(scenarios_)for(const auto &scenario:scenarios_->entries()) {
        int members=0;
        for(int i=0;i<scenario.squads.size();++i) {
            const auto source=u8(scenario.layout.deployments[i],0)&127;
            if(source>=50)return true;
            if(source>=30)members+=Scenarios::memberCount(scenario.squads[i]);
        }
        if(members>98)return true;
    }
    return false;
}
namespace {
QString classLabel(const QJsonObject &labels, int id, const QString &name) {
    const auto label = labels[QString::number(id)].toString();
    if (label.isEmpty()) return name;
    auto stock = label.section(" (", 0, 0);
    // Two legacy display abbreviations differ from the game's class-name text.
    if (stock == "Temple Cmdr") stock = "Temple Command";
    if (stock == "Danika Tendril") stock = "Danika";
    const auto compact = [](QString s) { return s.remove(' ').toLower(); };
    return name.simplified() == stock || compact(name.simplified()) == compact(label)
               ? label : name;
}
}
QString tableKey(Table t) {
    switch (t) {
    case Table::Classes:
        return "classes";
    case Table::Items:
        return "items";
    case Table::Consumables:
        return "consumables";
    }
    throw Error("Unknown record table");
}
const QVector<Field> &fields(Table table) {
    static const auto classes = [] {
        QVector<Field> f;
        auto add = [&](QString key, QString label, QString group, int offset, int width = 1,
                       QString choices = {}) {
            f.push_back({key, label, group, offset, width, false, choices});
        };
        add("unitSize", "Size", "Identity", ClassData::unitSizeOffset, 1, "UNIT_SIZES");
        add("sexOrVoice", "Body / voice", "Identity", 5, 1, "CLASS_SEX_VOICE");
        add("leadership", "Leadership", "Identity", 6, 1, "CLASS_LEADERSHIP");
        add("baseHp", "Base HP", "Stats", 8, 2);
        add("hpGrowth", "HP growth", "Growth", 10);
        const QStringList stats = {"STR", "VIT", "INT", "MEN", "AGI", "DEX"};
        for (int i = 0; i < stats.size(); ++i) {
            add(stats[i].toLower() + "Base", stats[i] + " base", "Stats", 12 + i * 4, 2);
            add(stats[i].toLower() + "Growth", stats[i] + " growth", "Growth", 14 + i * 4);
        }
        add("luck", "Base LCK", "Stats", 35);
        add("alignment", "Alignment", "Stats", 36);
        const QStringList res = {"Physical", "Wind", "Fire", "Earth", "Water", "Virtue", "Bane"};
        for (int i = 0; i < res.size(); ++i)
            add("res" + res[i], res[i], "Resistance", 37 + i);
        add("moveType", "Movement", "Identity", 44, 1, "MOVEMENT_TYPES");
        const QStringList equip = {"Weapon", "Body", "Off-hand", "Head"};
        for (int i = 0; i < equip.size(); ++i)
            add("equipment" + QString::number(i), equip[i], "Equipment", 46 + i * 2, 2,
                "ITEM_NAMES");
        add("fixedEquipment", "Fixed equipment mask", "Equipment", 54);
        const QStringList rows = {"Front", "Middle", "Rear"};
        for (int i = 0; i < rows.size(); ++i) {
            add("attack" + QString::number(i), rows[i] + " action", "Attacks", 55 + i * 2, 1,
                "ACTION_NAMES");
            add("attackCount" + QString::number(i), rows[i] + " count", "Attacks", 56 + i * 2);
        }
        add("physAtk", "Physical attack", "Combat", 61);
        add("magAtk", "Magic attack", "Combat", 62);
        add("physDef", "Physical defense", "Combat", 63);
        add("magDef", "Magic defense", "Combat", 64);
        add("baseClass", "Base growth class", "Growth", 65, 1, "CLASS_NAMES");
        add("baseTransitionLevel", "First transition level", "Growth", 66);
        add("intermediateClass", "Intermediate growth class", "Growth", 67, 1, "CLASS_NAMES");
        add("finalTransitionLevel", "Second transition level", "Growth", 68);
        add("classCopyMatch", "Default current class", "Growth", 69, 1, "CLASS_NAMES");
        add("element", "Default element", "Combat", 70, 1, "DEFAULT_ELEMENTS");
        add("itemCapacity", "Carried-item contribution", "Equipment",
            ClassData::itemCapacityOffset);
        for (int byte = 0; byte < 72; ++byte) {
            bool covered = false;
            for (const auto &field : f)
                if (byte >= field.offset && byte < field.offset + field.width)
                    covered = true;
            if (!covered)
                add("raw" + QString::number(byte), (byte < 4 ? QString("Name pointer byte %1 (managed by rebuild)").arg(byte)
                              : QString("Byte %1 — unknown / padding").arg(byte)), "Advanced",
                    byte);
        }
        return f;
    }();
    static const auto items = [] {
        QVector<Field> f = {{"equipType", "Equipment type", "Identity", ItemData::equipmentTypeOffset, 1, false, "EQUIP_TYPES"},
                            {"element", "Element", "Identity", 5, 1, false, "ELEMENT_NAMES"},
                            {"grade", "Grade", "Identity", 6},
                            {"price", "Price", "Identity", 8, 2}};
        const QStringList stats = {"STR", "INT", "AGI", "DEX", "VIT", "MEN"};
        for (int i = 0; i < stats.size(); ++i)
            f.push_back({stats[i].toLower(), stats[i], "Stats", 10 + i, 1, true});
        const QStringList res = {"Physical", "Wind", "Fire", "Earth", "Water", "Virtue", "Bane"};
        const QStringList keys = {"Phys", "Wind", "Fire", "Earth", "Water", "Virtue", "Bane"};
        for (int i = 0; i < res.size(); ++i)
            f.push_back({"res" + keys[i], res[i], "Resistance", 17 + i, 1, true});
        const QStringList growth = {"HpStr", "Unknown", "Int", "Agi", "Dex", "Vit", "Men", "Lck"};
        const QStringList labels = {"HP and STR", "Unused lane", "INT", "AGI",
                                    "DEX",        "VIT",         "MEN", "LCK"};
        for (int i = 0; i < 8; ++i)
            f.push_back({"growth" + growth[i],
                         labels[i],
                         "Growth",
                         24 + i / 4,
                         1,
                         false,
                         {},
                         2,
                         6 - 2 * (i % 4)});
        for (int logical = 0; logical < 32; ++logical) {
            int physical = logical < 28 ? logical + 4 : logical - 28;
            bool covered = false;
            for (const auto &field : f)
                if (physical >= field.offset && physical < field.offset + field.width)
                    covered = true;
            if (!covered)
                f.push_back({QString("b%1Raw").arg(logical), (logical == 12 ? QString("B12 — combat LCK modifier")
                              : logical == 23 ? QString("B23 — weapon status and special attack flags")
                              : logical == 24 ? QString("B24 — bit 0: anti-dragon defense; other bits unknown")
                              : logical >= 28 ? QString("B%1 — name pointer (managed by rebuild)").arg(logical)
                              : QString("B%1 — unknown / reserved").arg(logical)),
                             "Advanced", physical, 1, logical == 12});
        }
        return f;
    }();
    static const QVector<Field> consumables = {{"price", "Price (Goth)", "Values", 6, 2},
                                               {"flagHi", "Category metadata", "Advanced", 4, 2},
                                               {"tier", "Target mode (1: character, 2: squad)", "Advanced", 8},
                                               {"metadata", "Raw metadata byte", "Advanced", 9},
                                               {"raw10", "Raw byte 10", "Advanced", 10},
                                               {"raw11", "Raw byte 11", "Advanced", 11}};
    return table == Table::Classes ? classes : table == Table::Items ? items : consumables;
}
Project Project::fromRawRom(Rom rom, const QJsonObject &catalog) {
    rom.requireSupported();
    Project p;
    p.rom_ = std::move(rom);
    p.catalog_ = catalog;
    return p;
}
Project Project::fromRom(Rom rom, const QJsonObject &catalog) {
    rom.requireSupported();
    Project p;
    RomWriter restoration(rom.bytes());
    restoration.derived({{0x10,0x18}});
    if (!rom.revision()) {
        if (const auto cursor = CursorBoundary::read(rom)) {
            p.runtimeRom_ = rom;
            restoration.apply("remove-cursor-runtime",cursor->canonical(rom));
            rom = Rom::fromBytes(restoration.bytes());
        }
        p.movementTypes_ = MovementTypes::load(rom);
        if (const auto movement = MovementPlacement::read(rom)) {
            if (!p.runtimeRom_) p.runtimeRom_ = rom;
            restoration.apply("remove-movement-runtime",movement->canonical(rom));
            rom = Rom::fromBytes(restoration.bytes());
        }
    }
    if (const auto capacity=CapacityPlacement::read(rom)) {
        if (!p.runtimeRom_) p.runtimeRom_=rom;
        // Movement saved the capacity version of each shared instruction.
        // Restore capacity only at its authenticated recorded patch spans.
        RomWriter::Ranges shared;
        for(const auto &patch:capacity->patches)
            shared.append({patch.site,patch.site+patch.after.size()});
        restoration.allow("remove-capacity-runtime","remove-movement-runtime",shared);
        const auto canonical=capacity->canonical(rom);
        restoration.apply("remove-capacity-runtime",canonical.bytes());
        rom=Rom::fromBytes(restoration.bytes(),canonical.sourcePath());
    }
    p.rom_ = std::move(rom);
    if (!p.rom_.revision()) {
        p.scenarioBattlefields_ = readScenarioBattlefields(p.rom_);
        p.originalScenarioBattlefields_ = p.scenarioBattlefields_;
    }
    p.catalog_ = catalog;
    if (!p.rom_.revision()) p.catalog_["MOVEMENT_TYPES"] = p.movementTypes_.labels();
    p.catalog_["CLASS_LABELS"] = catalog.contains("CLASS_LABELS")
                                     ? catalog["CLASS_LABELS"] : catalog["CLASS_NAMES"];
    const auto classPlacement = ClassPlacement::read(p.rom_);
    if (!p.rom_.revision()) {
        try {
            p.originalItems_ = ItemData::load(p.rom_);
            p.weaponTypes_ = p.originalItems_->weaponTypes();
            p.setWeaponTypes(p.weaponTypes_.names());
        } catch (const Error &) {
            if (classPlacement && classPlacement->layout.items)
                throw;
        }
    }
    if (classPlacement)
        p.originalClasses_ = ClassData::load(p.rom_);
    else if (p.rom_.revision() == 0) {
        // Numeric records remain inspectable in ROM variants whose relocated
        // strings need a separate owner. Such names are not offered for editing.
        try {
            p.originalClasses_ = ClassData::loadRetail(p.rom_);
        } catch (const Error &) {
        }
    }
    for (auto table : {Table::Classes, Table::Items, Table::Consumables}) {
        auto &records = p.tables_[table];
        bool cls = table == Table::Classes;
        int count = cls ? 165 : 278, stride = cls ? 72 : 32;
        qsizetype base = cls ? 0x5dad8 + 72 - 12 : 0x62310 - 4;
        if (table == Table::Consumables) {
            count = 45;
            stride = 12;
            base = 0x645cc;
        }
        if (p.rom_.revision() == 1)
            base += 0x20;
        if (cls && classPlacement) {
            count = classPlacement->layout.count;
            base = classPlacement->dataRomOffset + classPlacement->layout.records -
                   classPlacement->layout.indexBase;
        }
        if (table == Table::Items && classPlacement && classPlacement->layout.items) {
            count = classPlacement->layout.itemCount;
            base = classPlacement->dataRomOffset + classPlacement->layout.items + 12 -
                   classPlacement->layout.indexBase;
        }
        auto names = catalog
                         .value(cls                     ? "CLASS_NAMES"
                                : table == Table::Items ? "ITEM_NAMES"
                                                        : "CONSUMABLE_NAMES")
                         .toObject();
        if (cls || table == Table::Items)
            for (auto it = names.begin(); it != names.end();) {
                bool valid = false;
                const auto id = it.key().toInt(&valid);
                if (valid && id >= count)
                    it = names.erase(it);
                else
                    ++it;
            }
        for (int id = 0; id < count; ++id) {
            Record r;
            r.id = id;
            r.romOffset = base + id * stride;
            r.name = names.value(QString::number(id))
                         .toString(QString("%1 %2").arg(cls ? "Class" : "Item").arg(id));
            if (cls && p.originalClasses_)
                r.name = classLabel(p.catalog_["CLASS_LABELS"].toObject(), id,
                                    decodeText(p.originalClasses_->entries()[id].name));
            if (table == Table::Items && p.originalItems_)
                r.name = decodeText(p.originalItems_->entries()[id].name);
            if (cls || table == Table::Items)
                names[QString::number(id)] = r.name;
            r.original = p.rom_.bytes().mid(r.romOffset, stride);
            r.bytes = r.original;
            if (r.bytes.size() != stride)
                throw Error("Truncated record table");
            if (table == Table::Consumables) {
                const auto pointer = u32(r.bytes, 0);
                const auto stringOffset = qint64(pointer) - 0x8012a100;
                const auto shift = p.rom_.revision() == 1 ? 0x20 : 0;
                if (stringOffset >= 0x66280 + shift && stringOffset < 0x665c4 + shift) {
                    const auto end = p.rom_.bytes().indexOf(char(0), stringOffset);
                    if (end >= stringOffset && end < 0x665c4 + shift)
                        r.name = decodeText(p.rom_.bytes().mid(stringOffset, end - stringOffset));
                }
                names[QString::number(id)] = r.name;
            }
            records.push_back(std::move(r));
        }
        if (cls)
            p.catalog_["CLASS_NAMES"] = names;
        if (table == Table::Items)
            p.catalog_["ITEM_NAMES"] = names;
        if (table == Table::Consumables)
            p.catalog_["CONSUMABLE_NAMES"] = names;
    }
    if (!p.rom_.revision() && AttackPlacement::read(p.rom_)) p.loadAttacks();
    p.setDeletedContent(readDeletedContent(p.rom_));
    return p;
}
const Record &Project::record(Table t, int row) const {
    const auto &records = tables_.at(t);
    if (row < 0 || row >= records.size())
        throw Error("Record index outside table");
    return records[row];
}
int Project::value(Table t, int row, int column) const {
    if (column < 0 || column >= fields(t).size())
        throw Error("Field index outside table");
    const auto &f = fields(t)[column];
    const auto &bytes = record(t, row).bytes;
    auto value = f.width == 2 ? int(u16(bytes, f.offset)) : int(u8(bytes, f.offset));
    if (f.bits < 8)
        value = (value >> f.shift) & f.maximum();
    return f.signedValue && value >= 128 ? value - 256 : value;
}
void Project::setValue(Table t, int row, int column, int value) {
    if (column < 0 || column >= fields(t).size())
        throw Error("Field index outside table");
    const auto &f = fields(t)[column];
    const auto kind=f.choices=="CLASS_NAMES"?QString("classes"):f.choices=="ITEM_NAMES"?QString("items"):f.choices=="ACTION_NAMES"?QString("attacks"):QString();
    if(!kind.isEmpty() && contentDeleted(kind,value))throw Error("This entry was deleted; choose an existing entry");
    if (value < f.minimum() || value > f.maximum())
        throw Error("Field value outside its stored range");
    auto bytes = record(t, row).bytes;
    if (f.width == 2)
        put16(bytes, f.offset, quint16(value));
    else if (f.bits < 8)
        put8(bytes, f.offset,
             quint8((u8(bytes, f.offset) & ~(f.maximum() << f.shift)) | (value << f.shift)));
    else
        put8(bytes, f.offset, quint8(value));
    replaceBytes(t, row, bytes);
}
void Project::loadAttacks() {
    if (!attacks_) {
        attacks_ = AttackData::load(rom_);
        setAttacks(attacks_->json());
    }
}
void Project::syncActionDescriptions() {
    if (rom_.revision() != 0 || !attacks_ || !texts_.contains("actions"))
        return;
    auto &bank = texts_["actions"];
    const int target = qMax(bank.spec.count, int(attacks_->entries().size()));
    while (bank.entries.size() < target)
        bank.entries.push_back({{}, {}});
    while (bank.entries.size() > target)
        bank.entries.removeLast();
}
void Project::setAttacks(const QJsonObject &value) {
    auto next = attacks_ ? *attacks_ : AttackData::load(rom_);
    next.apply(value);
    for (const auto &attack : next.entries()) validateEffectArtwork(rom_, attack.visual);
    QJsonObject names;
    names["0"] = "None";
    for (int id = 1; id < next.entries().size(); ++id)
        if (!contentDeleted("attacks",id)) names[QString::number(id)] = AttackData::displayName(next.entry(id));
    catalog_["ACTION_NAMES"] = names;
    attacks_ = std::move(next);
    syncActionDescriptions();
}
void Project::replaceBytes(Table t, int row, const QByteArray &bytes) {
    if (bytes.size() != record(t, row).bytes.size())
        throw Error("Record size changed unexpectedly");
    if (t == Table::Classes && originalClasses_ &&
        bytes.first(4) != record(t, row).original.first(4))
        throw Error("Class name pointers are allocated during rebuild; edit the name instead");
    if (t == Table::Items && originalItems_ && bytes.first(4) != record(t, row).original.first(4))
        throw Error("Item name pointers are allocated during rebuild; edit the name instead");
    if (t == Table::Consumables && bytes.first(4) != record(t, row).original.first(4))
        throw Error("Consumable name pointers must retain their loaded allocation");
    tables_.at(t)[row].bytes = bytes;
}
int Project::changedRecords() const {
    int count =
        int(classNames_.size() + addedClasses_.size() + itemNames_.size() + addedItems_.size()) + int(personalNames_.has_value()) + int(replacedClassAssets_.size()) + (deletedContent_!=readDeletedContent(rom_));
    count += int(codePatches().size());
    if (originalItems_ && weaponTypes_.names() != originalItems_->weaponTypes().names()) ++count;
    if (!rom_.revision() && movementTypes_.modified()) ++count;
    if (attacks_ && attacks_->modified()) ++count;
    if (nameTables_ && nameTables_->modified()) ++count;
    for (const auto &[table, records] : tables_)
        for (const auto &r : records)
            if (r.original != r.bytes)
                ++count;
    for (const auto &bank : texts_)
        for (const auto &entry : bank.entries)
            if (entry.bytes != entry.original)
                ++count;
    if (promotion_ && promotion_->modified())
        ++count;
    if (shops_)
        count += shops_->changedShops();
    if (consumableEffects_ && consumableEffects_->modified())
        ++count;
    if (tools_ && tools_->modified())
        ++count;
    if (icons_ && icons_->modified())
        ++count;
    if (avatars_ && avatars_->modified())
        ++count;
    if (army_ && army_->modified())
        ++count;
    if (combat_ && combat_->modified()) ++count;
    if (animationRoutes_ && animationRoutes_->modified() &&
        (!animationSequences_ || animationRoutes_->json()!=animationSequences_->baseRoutes(AnimationRoutes::load(rom_)).json())) ++count;
    if (animationOverrides_ && animationOverrides_->modified()) ++count;
    if (animationSequences_ && animationSequences_->modified()) ++count;
    if (encounters_)
        count += encounters_->changedRows();
    if (training_ && training_->modified()) ++count;
    if (scenarios_)
        count += scenarios_->changedScenarios();
    if (scenarioBattlefields_ != originalScenarioBattlefields_) count += scenarioBattlefields_.size();
    if (world_)
        count += world_->changedEntries();
    if (campaignMap_) count += campaignMap_->changedNodes();
    if (mapEdits_) count += mapEdits_->changedMaps();
    if (dialogues_)
        count += dialogues_->changedEntries();
    if (scenePrograms_)
        count += scenePrograms_->changedPrograms();
    if (sceneEvents_)
        count += sceneEvents_->changedSites();
    return count;
}
void Project::validateItemReferences() const {
    const int count = int(records(Table::Items).size());
    auto check = [&](int value, int before, const QString &context) {
        if (value >= count && value != before)
            throw Error(
                context +
                QString(" references item %1, which is absent from this project").arg(value));
    };
    for (const auto &r : records(Table::Classes))
        for (int at = 46; at <= 52; at += 2)
            check(u16(r.bytes, at), r.romOffset < 0 ? -1 : u16(r.original, at), "Class equipment");
    if (shops_)
        for (int id = 1; id < shops_->size(); ++id)
            for (int item : shops_->stock(id).equipment)
                check(item, shops_->originalStock(id).equipment.contains(quint16(item)) ? item : -1,
                      "Shop stock");
    if (encounters_) {
        const auto original = CreatureRewards::load(rom_);
        for (int id = 0; id < CreatureRewards::count; ++id)
            for (int slot = 0; slot < 3; ++slot) {
                const int item = encounters_->rewards().row(id).outcomes[slot];
                if (item & 0x8000)
                    check(item & 0x7fff,
                          item == original.row(id).outcomes[slot] ? item & 0x7fff : -1,
                          "Encounter reward");
            }
        for (const auto &s : encounters_->customSquads().profiles()) {
            for (const auto &m : s.members)
                for (int item : m.equipment)
                    check(item, -1, "Custom squad equipment");
            for (int item : s.rewards.outcomes)
                if (item & 0x8000)
                    check(item & 0x7fff, -1, "Custom squad reward");
        }
    }
    if (scenarios_)
        for (const auto &s : scenarios_->entries()) {
            const auto &original = scenarios_->original(s.key);
            for (int row = 0; row < s.squads.size(); ++row) {
                int prior = -1;
                for (int i = 0; i < original.layout.deployments.size(); ++i)
                    if ((u8(original.layout.deployments[i], 0) & 127) ==
                        (u8(s.layout.deployments[row], 0) & 127))
                        prior = i;
                for (const int at : {2, 4, 9, 11, 18, 20})
                    check(u16(s.squads[row], at), prior < 0 ? -1 : u16(original.squads[prior], at),
                          "Scenario equipment");
                const auto &d = s.layout.deployments[row];
                const int value = u16(d, 11);
                if (u8(d, 10) || (value & 0x8000))
                    check(value & 0x7fff,
                          prior < 0 ? -1 : u16(original.layout.deployments[prior], 11) & 0x7fff,
                          "Scenario reward");
            }
        }
    if (world_) {
        const auto plan = world_->plan();
        for (auto it = plan.treasures.begin(); it != plan.treasures.end(); ++it) {
            const auto &original = world_->original(it.key()).treasures;
            for (int row = 0; row < ScenarioWorld::treasureCount(it.value()); ++row) {
                const auto r = ScenarioWorld::treasureRecord(it.value(), row);
                if (u8(r, 3) != 1)
                    continue;
                int before = -1;
                for (int old = 0; old < ScenarioWorld::treasureCount(original); ++old) {
                    const auto previous = ScenarioWorld::treasureRecord(original, old);
                    if (u8(previous, 0) == u8(r, 0) && u8(previous, 3) == 1)
                        before = u16(previous, 4);
                }
                check(u16(r, 4), before, "Treasure");
            }
        }
    }
    if (animationRoutes_)
        for (auto it = animationRoutes_->edits().begin(); it != animationRoutes_->edits().end();
             ++it)
            check(it->equipmentArt, -1, "Class artwork");
}
ItemNameFont itemNameFont(const QByteArray &name) {
    return name.contains(char(0x0e)) ? ItemNameFont::Small : ItemNameFont::Normal;
}
QByteArray encodeItemName(const QString &name, ItemNameFont font) {
    const auto lines = name.split('\n');
    if (lines.size() > (font == ItemNameFont::Small ? 2 : 1))
        throw Error("Normal font uses one line; Small supports up to two lines");
    if (name.size() - (lines.size() - 1) > 32)
        throw Error("Enter an item name of at most 32 characters");
    for (const auto &line : lines) {
        if (line.trimmed().isEmpty()) throw Error("Item name lines cannot be empty");
        for (auto c : line)
            if (c.unicode() < 32 || c.unicode() > 126)
                throw Error("Use printable game characters for item names");
    }
    if (font == ItemNameFont::Normal) return name.toLatin1();
    // Native small-font span. Retail two-line names indent the second line by 12 pixels.
    return QByteArray(1, 0x0e) + lines.join(QString::fromLatin1("\x10" "c")).toLatin1() +
           QByteArray(1, 0x0f);
}
QByteArray Project::itemNameBytes(int row) const {
    record(Table::Items, row);
    if (!originalItems_)
        throw Error("Item names require a supported source layout");
    const int count = int(originalItems_->entries().size());
    return itemNames_.value(row, row < count ? originalItems_->entries()[row].name
                                             : addedItems_[row - count].name);
}
ItemData Project::itemData() const {
    if (!originalItems_)
        throw Error("Expandable items require a supported source layout");
    auto result = *originalItems_;
    for (const auto &a : addedItems_) {
        const int id = result.append(1, a.name);
        result.set(id, a);
    }
    for (int id = 0; id < records(Table::Items).size(); ++id)
        result.set(id, {record(Table::Items, id).bytes, itemNameBytes(id)});
    result.setWeaponTypes(weaponTypes_);
    return result;
}
void Project::setWeaponTypes(const QJsonObject &names) {
    if (!originalItems_) throw Error("Custom weapon types require a supported US revision 0 ROM");
    auto next = weaponTypes_;
    next.setNames(names);
    auto labels = catalog_["EQUIP_TYPES"].toObject();
    for (auto it = labels.begin(); it != labels.end();)
        if (WeaponTypes::customId(it.key().toInt())) it = labels.erase(it);
        else ++it;
    for (auto it = names.begin(); it != names.end(); ++it) labels[it.key()] = it.value();
    weaponTypes_ = std::move(next);
    catalog_["EQUIP_TYPES"] = labels;
}
int Project::createWeaponType(const QString &name) {
    const auto trimmed = name.trimmed();
    const auto labels = catalog_["EQUIP_TYPES"].toObject();
    for (const auto &label : labels)
        if (label.toString().compare(trimmed, Qt::CaseInsensitive) == 0)
            throw Error("An equipment type already uses this name");
    QSet<int> used;
    for (const auto &record : records(Table::Items))
        if (!contentDeleted("items",record.id)) used.insert(u8(record.bytes, 4));
    auto next = weaponTypes_;
    const auto id = next.create(trimmed, used);
    setWeaponTypes(next.names());
    return id;
}
void Project::setItemNameBytes(int row, const QByteArray &name) {
    auto data = itemData();
    auto a = data.entries().at(row);
    a.name = name;
    data.set(row, a);
    const int count = int(originalItems_->entries().size());
    const auto original =
        row < count ? originalItems_->entries()[row].name : addedItems_[row - count].name;
    if (name == original)
        itemNames_.remove(row);
    else
        itemNames_[row] = name;
    tables_.at(Table::Items)[row].name = decodeText(name);
    auto names = catalog_["ITEM_NAMES"].toObject();
    names[QString::number(row)] = decodeText(name);
    catalog_["ITEM_NAMES"] = names;
}
int Project::appendItemAsset(const ItemAsset &a, const QByteArray &description) {
    auto data = itemData();
    const int id = nextContentId("items",data.entries().size());
    if (id==data.entries().size()) data.append(1,a.name);
    data.set(id, a);
    loadTexts();
    if (id < records(Table::Items).size()) {
        auto record=a.record;record.replace(0,4,this->record(Table::Items,id).original.first(4));
        replaceBytes(Table::Items,id,record);setItemNameBytes(id,a.name);
        texts_["items"].entries[id].bytes=description;markContentDeleted("items",id,false);return id;
    }
    if (texts_["items"].entries.size() != id || description.contains("\r\n"))
        throw Error("Item descriptions disagree with the item table");
    addedItems_ << a;
    tables_.at(Table::Items).push_back({id, decodeText(a.name), a.record, a.record, -1});
    texts_["items"].entries.push_back({description, description});
    auto names = catalog_["ITEM_NAMES"].toObject();
    names[QString::number(id)] = decodeText(a.name);
    catalog_["ITEM_NAMES"] = names;
    return id;
}
int Project::appendItem(int source, const QString &name) {
    auto next = *this;
    next.loadTexts();
    next.loadIconArtwork();
    next.loadAnimationRoutes();
    auto data = next.itemData();
    auto asset=data.entries()[source];asset.name=encodeItemName(name);
    const int id=next.appendItemAsset(asset,next.texts_["items"].entries[source].bytes);
    if (next.icons_->equipmentCount()+1==id) next.icons_->appendEquipment(source);
    else next.icons_->setWords(quint16(id),next.icons_->words(quint16(source)));
    next.animationRoutes_->cloneEquipment(source, id);
    *this = std::move(next);
    return id;
}
int Project::createItem(const QString &name) {
    auto next = *this;
    next.loadTexts();
    next.loadIconArtwork();
    next.loadAnimationRoutes();
    ItemAsset asset{QByteArray(32, 0), encodeItemName(name)};
    // An uneventful accessory: no inherited stats, effects, description or artwork.
    put8(asset.record, 4, 25);
    put8(asset.record, 6, 1);    // Zero prevents selection in the game's Equip menu.
    put16(asset.record, 8, 100); // Zero triggers divide-by-zero if stocked in a shop.
    const int id = next.appendItemAsset(asset, {});
    if (next.icons_->equipmentCount()+1==id) next.icons_->appendEquipment(1);
    QImage blank(16, 16, QImage::Format_RGBA8888);
    blank.fill(Qt::transparent);
    next.icons_->setWords(quint16(id), next.icons_->mapImage(quint16(id), blank));
    next.animationRoutes_->newEquipment(id);
    *this = std::move(next);
    return id;
}
QByteArray encodeClassName(const QString &name) {
    if (name.trimmed().isEmpty())
        throw Error("Enter a class name");
    const auto lines = name.split('\n');
    if (lines.size() > 2)
        throw Error("Class names support at most two lines");
    QVector<QByteArray> encoded;
    for (const auto &line : lines) {
        if (line.trimmed().isEmpty())
            throw Error("Class name lines cannot be empty");
        QByteArray bytes;
        for (const auto character : line) {
            if (character.unicode() < 32 || character.unicode() > 126)
                throw Error("Use printable game characters in class names");
            bytes.append(char(character.unicode()));
        }
        encoded.push_back(bytes);
    }
    // All seven two-line retail names use this native name framing.
    return encoded.size() == 1 ? encoded[0]
                               : QByteArray(1, 0x0e) + encoded[0] + QByteArray::fromHex("1063") +
                                     encoded[1] + QByteArray(1, 0x0f);
}
const ClassAsset &Project::classAsset(int row) const {
    record(Table::Classes, row);
    if (!originalClasses_)
        throw Error("This ROM's class names need a supported source layout before editing");
    if (replacedClassAssets_.contains(row)) return replacedClassAssets_.constFind(row).value();
    const auto originalCount = originalClasses_->entries().size();
    return row < originalCount ? originalClasses_->entries()[row]
                               : addedClasses_[row - originalCount];
}
QByteArray Project::classNameBytes(int row) const {
    return classNames_.value(row, classAsset(row).name);
}
void Project::setClassNameBytes(int row, const QByteArray &name) {
    classNameBytes(row);
    auto candidate = classData();
    auto entry = candidate.entries()[row];
    entry.name = name;
    candidate.set(row, entry);
    if (name == classAsset(row).name)
        classNames_.remove(row);
    else
        classNames_[row] = name;
    tables_.at(Table::Classes)[row].name =
        classLabel(catalog_["CLASS_LABELS"].toObject(), row, decodeText(name));
    auto names = catalog_["CLASS_NAMES"].toObject();
    names[QString::number(row)] = tables_.at(Table::Classes)[row].name;
    catalog_["CLASS_NAMES"] = names;
}
PersonalNames Project::personalNames() const {
    if (!originalClasses_) throw Error("Personal names require a supported class table");
    return personalNames_.value_or(originalClasses_->personalNames());
}
void Project::loadNameTables() {if(!nameTables_)nameTables_.emplace(rom_);}
void Project::setNameTables(const QJsonObject &object) {
    loadNameTables();auto next=*nameTables_;next.apply(object);
    for(int id=1;id<45;++id)tables_.at(Table::Consumables)[id].name=next.consumableName(id);
    auto labels=catalog_["CONSUMABLE_NAMES"].toObject();
    for(int id=1;id<45;++id)labels[QString::number(id)]=next.consumableName(id);
    catalog_["CONSUMABLE_NAMES"]=labels;nameTables_=std::move(next);
}
void Project::setPersonalNames(const QJsonObject &value) {
    auto next = personalNames(); next.apply(value);
    if (next.json() == originalClasses_->personalNames().json()) personalNames_.reset();
    else personalNames_ = std::move(next);
}
ClassData Project::classData() const {
    if (!originalClasses_)
        throw Error("Class data requires a supported source layout");
    auto result = *originalClasses_;
    result.setPersonalNames(personalNames());
    for (const auto &asset : addedClasses_) {
        const auto id = result.append(0, asset.name);
        result.set(id, asset);
    }
    const auto &records = tables_.at(Table::Classes);
    if (records.size() != result.entries().size())
        throw Error("Class record and asset counts disagree");
    for (int id = 0; id < records.size(); ++id) {
        auto entry = classAsset(id);
        entry.record = records[id].bytes;
        entry.name = classNameBytes(id);
        result.set(id, entry);
    }
    if (army_)
        army_->applyRoutes(result);
    result.setMovementPriority(movementTypes_.priorityBytes());
    return result;
}
int Project::classDescriptionIndex(int classId) {
    if (classId < 0 || classId > 255)
        throw Error("Class ID is outside its byte-sized representation");
    return classId < 165 ? classId : classId + 60;
}
int Project::appendClassAsset(const ClassAsset &asset, const QByteArray &description,
                              int promotionTemplate) {
    auto classes = classData();
    const auto id = nextContentId("classes",classes.entries().size());
    if (id==classes.entries().size()) classes.append(0,asset.name);
    classes.set(id, asset);
    if (description.contains("\r\n"))
        throw Error("Class descriptions cannot contain a description delimiter");
    loadTexts();
    loadPromotion();
    auto &bank = texts_["classes"];
    if (id < records(Table::Classes).size()) {
        auto replacement=asset;replacement.record.replace(0,4,record(Table::Classes,id).original.first(4));
        replacedClassAssets_[id]=replacement;
        replaceBytes(Table::Classes,id,replacement.record);setClassNameBytes(id,asset.name);
        bank.entries[classDescriptionIndex(id)].bytes=description;
        promotion_->growToClassCount(records(Table::Classes).size());
        promotion_->gates.replace(id*8,8,promotion_->gates.mid(promotionTemplate*8,8));
        promotion_->masks[id]=promotion_->masks[promotionTemplate];
        promotion_->flags[id]=promotion_->flags[promotionTemplate];
        auto assignments=promotion_->families["assignments"].toArray();assignments[id]=assignments[promotionTemplate];
        promotion_->families["assignments"]=assignments;
        auto names=personalNames();names.assign(id,-1);setPersonalNames(names.json());
        markContentDeleted("classes",id,false);
        return id;
    }
    if (bank.entries.size() != classDescriptionIndex(id) ||
        (promotion_->classCount() != 81 && promotion_->classCount() != id))
        throw Error("Class, description and promotion counts disagree");
    if (promotion_->appendClass(promotionTemplate) != id)
        throw Error("Promotion append produced a different class ID");
    addedClasses_.push_back(asset);
    bank.entries.push_back({description, description});
    auto &rows = tables_.at(Table::Classes);
    rows.push_back({id, decodeText(asset.name), asset.record, asset.record, -1});
    auto names = catalog_["CLASS_NAMES"].toObject();
    names[QString::number(id)] = rows.last().name;
    catalog_["CLASS_NAMES"] = names;
    return id;
}
int Project::appendClass(int templateId, const QString &name, bool promotable) {
    if (templateId < 1 || templateId >= records(Table::Classes).size() || contentDeleted("classes", templateId))
        throw Error("Choose an existing nonempty class as the template");
    auto candidate = *this;
    candidate.loadTexts();
    auto classes = candidate.classData();
    const int id=candidate.nextContentId("classes",classes.entries().size());
    auto asset=classes.entries()[templateId];asset.name=encodeClassName(name);
    if (!u8(asset.record,69) && (templateId==10 || templateId==25 || templateId==123)) put8(asset.record,69,quint8(templateId));
    const auto sourceText = classDescriptionIndex(templateId);
    const auto &bank = candidate.texts_["classes"];
    if (sourceText >= bank.entries.size())
        throw Error("The template class description is missing");
    candidate.appendClassAsset(asset, bank.entries[sourceText].bytes, templateId);
    if (!promotable)
        candidate.promotion_->assign(id, 0);
    candidate.copyClassVisuals(templateId, id);
    auto names = candidate.personalNames();
    names.assign(id, names.assignment(templateId));
    candidate.setPersonalNames(names.json());
    candidate.loadTools();
    candidate.tools_->copyClassAffinity(templateId, id);
    candidate.loadEncounters();
    candidate.encounters_->copyClassPersuasion(templateId, id);
    *this = std::move(candidate);
    return id;
}
int Project::createClass(const QString &name) {
    auto candidate = *this;
    const int id = candidate.nextContentId("classes",candidate.records(Table::Classes).size());
    // The starter uses existing visuals, but no existing class's gameplay record.
    ClassAsset asset{QByteArray(72, 0), candidate.classData().entries()[5].appearance,
                     encodeClassName(name), 0, candidate.classAsset(5).fieldSpriteSlot};
    put8(asset.record, ClassData::unitSizeOffset, 1);
    put16(asset.record, 8, 1); // Nonzero starting HP and six base stats.
    for (int offset = 12; offset <= 32; offset += 4)
        put16(asset.record, offset, 1);
    put8(asset.record, 35, 50);
    put8(asset.record, 36, 50);
    put8(asset.record, 44, 2); // Plain movement.
    put8(asset.record, 65, quint8(id));
    put8(asset.record, 66, 255); // No automatic growth-class transitions.
    put8(asset.record, 67, quint8(id));
    put8(asset.record, 68, 255);
    put8(asset.record, 70, 255); // Random / no fixed element.
    candidate.appendClassAsset(asset, {}, 0);
    for (int field = 0; field < 8; ++field)
        candidate.promotion_->setGate(id, field, field == 7 ? 100 : 0);
    candidate.promotion_->assign(id, 0);
    candidate.promotion_->setMask(id, 1); // Ordinary humanoid compatibility.
    candidate.promotion_->flags[id] = 0;
    candidate.copyClassVisuals(5, id);
    *this = std::move(candidate);
    return id;
}
void Project::copyClassVisuals(int sourceId, int targetId) {
    loadAnimationRoutes();
    animationRoutes_->cloneClass(sourceId, targetId);
    animationSequences_->cloneClass(sourceId, targetId);
    loadAnimationOverrides();
    if(animationOverrides_->available()) {
        QJsonArray entries;
        for (const auto &v:animationOverrides_->entries()) if (v.toObject()["classId"].toInt()!=targetId) entries.append(v);
        for(const auto &value:animationOverrides_->entries()) {
            auto row=value.toObject();
            if(row["classId"].toInt()==sourceId){row["classId"]=targetId;entries<<row;}
        }
        if(entries!=animationOverrides_->entries())animationOverrides_->setEntries(entries,rom_,classData(),*animationRoutes_);
    } else {
        for(const auto &row:animationOverrides_->image().rows())
            if(row[0]==sourceId)throw Error("This template has advanced animation overrides that cannot be copied to a new class; choose a template with an editable animation assignment");
    }
    if (replacedClassAssets_.contains(targetId)) {
        loadArmyArtwork();loadAvatarArtwork();
        if (army_->routes().contains(targetId)) {
            auto data=classData();
            const auto source=data.entries()[sourceId];
            army_->setRoute(data,targetId,ArmyArtwork::classLane(source),ArmyArtwork::classModel(source));
        }
    }
    if (army_ && army_->routes().contains(sourceId)) {
        const auto route = army_->routes()[sourceId];
        army_->setRoute(classData(), targetId, route.lane, route.model);
    }
    if (avatars_) {
        const auto current = classData();
        for (int selector = 0; selector < 2; ++selector) {
            const auto words = avatars_->words(current, sourceId, selector);
            avatars_->restore(targetId, selector);
            if (!words.isEmpty())
                avatars_->setWords(current, targetId, selector, words);
        }
    }
}
void Project::loadTexts() {
    if (texts_.isEmpty())
        texts_ = TextBank::load(rom_);
    syncActionDescriptions();
}
void Project::loadPromotion() {
    if (!promotion_)
        promotion_ = Promotion::load(rom_);
}
void Project::loadShops() {
    if (!shops_)
        shops_ = Shops::load(rom_);
}
void Project::setShops(const QJsonObject &value) {
    loadShops();
    shops_->apply(value);
}
void Project::loadConsumableEffects() {
    if (!consumableEffects_)
        consumableEffects_ = ConsumableEffects::load(rom_);
}
void Project::loadTools() {
    if (!tools_)
        tools_ = ToolSettings::load(rom_);
}
void Project::setTools(const QJsonObject &value) {
    loadTools();
    tools_->apply(value);
}
void Project::importLegacyTools(const QJsonObject &object) {
    const auto patches = object["patches"].toObject();
    if (patches.contains("tools") && !patches["tools"].isObject())
        throw Error("Imported tool settings must be an object");
    const auto tools = patches["tools"].toObject();
    const auto owner = object["rebuild_owners"].toObject();
    QJsonValue percent(QJsonValue::Undefined);
    if (tools.contains("experience-size-scale")) {
        const auto value = tools["experience-size-scale"].toObject();
        if (value["schema"] != 1 || !value.contains("percent"))
            throw Error("Invalid imported experience setting");
        percent = value["percent"];
    }
    if (owner.contains("experience_scale_percent")) {
        if (!percent.isUndefined() && percent != owner["experience_scale_percent"])
            throw Error("Imported experience settings disagree");
        percent = owner["experience_scale_percent"];
    }
    QJsonValue chaos(QJsonValue::Undefined);
    if (tools.contains("cf-army-counter"))
        chaos = tools["cf-army-counter"];
    if (owner.contains("chaos_frame_counter")) {
        if (!chaos.isUndefined() && chaos != owner["chaos_frame_counter"])
            throw Error("Imported Chaos Frame settings disagree");
        chaos = owner["chaos_frame_counter"];
    }
    QJsonObject displays;
    for (const auto &[id, ownerKey, field] :
         {std::tuple{"character-card-luck", "character_card_luck", "characterCardLuck"},
          std::tuple{"squad-menu-alignment", "squad_menu_alignment", "squadMenuAlignment"},
          std::tuple{"high-attack-streamsplit", "high_attack_streamsplit", "highAttackStreamSplit"}}) {
        QJsonValue value(QJsonValue::Undefined);
        if (tools.contains(id))
            value = tools[id];
        if (owner.contains(ownerKey)) {
            if (!value.isUndefined() && value != owner[ownerKey])
                throw Error("Imported Tools settings disagree: " + QString(id));
            value = owner[ownerKey];
        }
        if (!value.isUndefined())
            displays[field] = value;
    }
    if (!percent.isUndefined() || !chaos.isUndefined() || !displays.isEmpty()) {
        loadTools();
        auto settings = tools_->json();
        if (!percent.isUndefined())
            settings["experienceScalePercent"] = percent;
        if (!chaos.isUndefined())
            settings["chaosFrameCounter"] = chaos;
        for (auto it = displays.begin(); it != displays.end(); ++it)
            settings[it.key()] = it.value();
        setTools(settings);
    }
}
void Project::loadEncounters() {
    if (!encounters_)
        encounters_ = Encounters::load(rom_, int(records(Table::Classes).size()));
}
void Project::setEncounters(const QJsonObject &value) {
    loadEncounters();
    encounters_->apply(value, int(records(Table::Classes).size()));
}
std::shared_ptr<const StoryRoutes> Project::storyRoutes() const {
    if (!storyRoutes_)
        storyRoutes_ = std::make_shared<const StoryRoutes>(rom_);
    return storyRoutes_;
}
void Project::loadTraining() {
    if (!training_)
        training_ = Training::load(rom_, storyRoutes().get());
}
void Project::setTraining(const QJsonObject &value) {
    loadTraining(); training_->apply(value,classData(),int(records(Table::Items).size()));
}
void Project::loadScenarios() {
    if (!scenarios_) {
        scenarios_ = Scenarios::load(rom(), battlefieldRom_.has_value());
        for (const auto &value : scenarioBattlefields_) {
            const auto row = value.toObject();
            scenarios_->setAuthoredScenario(row["key"].toInt(), row["name"].toString());
        }
    }
    if(sceneEvents_)scenarios_->setNewCampaign(!NewCampaign::settings(*sceneEvents_).isEmpty());
}
void Project::loadWorld() {
    if (!world_)
        world_ = ScenarioWorld::load(rom());
    QSet<int> editableKeys;
    for (const auto &value : scenarioBattlefields_)
        editableKeys.insert(value.toObject()["key"].toInt());
    world_->setEditableSiteKeys(editableKeys);
}
bool Project::isAuthoredScenario(int key) const {
    for (const auto &value : scenarioBattlefields_)
        if (value.toObject()["key"].toInt() == key)
            return true;
    return false;
}
void Project::loadCampaignMap() {
    if (!campaignMap_)
        campaignMap_.emplace(rom_, storyRoutes().get());
}
void Project::preloadAllDomains() {
    if (rom_.revision() != 0) {
        loadTexts();
        return;
    }
    const Rom &baseRom = rom_;
    const Rom &activeRom = rom();
    (void)baseRom.sha256Hex();
    if (&activeRom != &baseRom)
        (void)activeRom.sha256Hex();
    const bool hasBattlefieldRom = battlefieldRom_.has_value();
    const int classCount = int(records(Table::Classes).size());
    const ClassData origClasses = originalClasses_.value_or(ClassData{});

    QMap<QString, TextBank> loadedTexts;
    std::optional<Promotion> loadedPromotion;
    std::optional<Shops> loadedShops;
    std::optional<ConsumableEffects> loadedConsumableEffects;
    std::optional<Encounters> loadedEncounters;
    std::optional<Scenarios> loadedScenarios;
    std::optional<ScenarioWorld> loadedWorld;
    std::optional<MapEdits> loadedMapEdits;
    std::optional<AttackData> loadedAttacks;
    std::shared_ptr<const StoryRoutes> loadedStoryRoutes;
    std::optional<CampaignMap> loadedCampaignMap;
    std::optional<Training> loadedTraining;
    std::optional<ScenePrograms> loadedScenePrograms;
    std::optional<SceneEvents> loadedSceneEvents;
    std::optional<Dialogues> loadedDialogues;
    std::optional<NameTables> loadedNameTables;
    std::optional<ToolSettings> loadedTools;
    std::optional<AvatarArtwork> loadedAvatars;
    std::optional<IconArtwork> loadedIcons;
    std::optional<CategoryIcons> loadedCategoryIcons;
    std::optional<ArmyArtwork> loadedArmy;
    std::optional<CombatArtwork> loadedCombat;
    std::optional<AnimationSequences> loadedAnimSeqs;
    std::optional<AnimationRoutes> loadedAnimRoutes;
    std::optional<AnimationOverrides> loadedAnimOverrides;

    std::exception_ptr requiredError;
    std::mutex errorMutex;
    auto recordRequiredError = [&] {
        std::lock_guard<std::mutex> lock(errorMutex);
        if (!requiredError)
            requiredError = std::current_exception();
    };
    auto tryOptional = [](const auto &fn) {
        try {
            fn();
        } catch (const std::exception &) {
        }
    };

    std::vector<std::function<void()>> tasks;
    if (texts_.isEmpty())
        tasks.emplace_back([&] {
            try {
                loadedTexts = TextBank::load(baseRom);
            } catch (...) {
                recordRequiredError();
            }
        });
    if (!promotion_)
        tasks.emplace_back([&] {
            try {
                loadedPromotion = Promotion::load(baseRom);
            } catch (...) {
                recordRequiredError();
            }
        });
    if (!shops_)
        tasks.emplace_back([&] {
            try {
                loadedShops = Shops::load(baseRom);
            } catch (...) {
                recordRequiredError();
            }
        });
    if (!consumableEffects_)
        tasks.emplace_back([&] {
            try {
                loadedConsumableEffects = ConsumableEffects::load(baseRom);
            } catch (...) {
                recordRequiredError();
            }
        });
    if (!encounters_)
        tasks.emplace_back([&] {
            try {
                loadedEncounters = Encounters::load(baseRom, classCount);
            } catch (...) {
                recordRequiredError();
            }
        });
    if (!scenarios_)
        tasks.emplace_back([&] {
            try {
                loadedScenarios = Scenarios::load(activeRom, hasBattlefieldRom);
            } catch (...) {
                recordRequiredError();
            }
        });
    if (!world_)
        tasks.emplace_back([&] {
            try {
                loadedWorld = ScenarioWorld::load(activeRom);
            } catch (...) {
                recordRequiredError();
            }
        });
    if (!scenePrograms_)
        tasks.emplace_back([&] {
            tryOptional([&] { loadedScenePrograms = ScenePrograms::load(baseRom); });
        });
    if (!sceneEvents_)
        tasks.emplace_back([&] {
            tryOptional([&] { loadedSceneEvents = SceneEvents::load(baseRom); });
        });
    if (!dialogues_)
        tasks.emplace_back([&] {
            tryOptional([&] { loadedDialogues = Dialogues::load(baseRom); });
        });
    if (!storyRoutes_ || !campaignMap_ || !training_)
        tasks.emplace_back([&] {
            tryOptional([&] {
                auto routes = storyRoutes_ ? storyRoutes_ : std::make_shared<const StoryRoutes>(baseRom);
                loadedStoryRoutes = routes;
                if (!campaignMap_)
                    loadedCampaignMap.emplace(baseRom, routes.get());
                if (!training_)
                    loadedTraining = Training::load(baseRom, routes.get());
            });
        });
    if (!animationSequences_ || !animationRoutes_ || !animationOverrides_)
        tasks.emplace_back([&] {
            tryOptional([&] {
                auto seqs = animationSequences_ ? *animationSequences_
                                                : AnimationSequences::load(baseRom);
                const auto rawRoutes = AnimationRoutes::load(baseRom);
                BodyVisualPolicyImage::validate(baseRom, rawRoutes);
                BodySelectionImage::validate(baseRom, rawRoutes.privatePoses());
                PoseRuntimeImage::validate(baseRom, rawRoutes.privatePoses(),
                                           seqs.sourceRequiresWideStates(),
                                           rawRoutes.hasBodyPolicies());
                auto routes = seqs.baseRoutes(rawRoutes);
                auto overrides = AnimationOverrides::load(baseRom, origClasses, rawRoutes);
                loadedAnimSeqs = std::move(seqs);
                loadedAnimRoutes = std::move(routes);
                loadedAnimOverrides = std::move(overrides);
            });
        });
    if (!attacks_)
        tasks.emplace_back([&] {
            tryOptional([&] {
                auto data = AttackData::load(baseRom);
                for (const auto &attack : data.entries())
                    validateEffectArtwork(baseRom, attack.visual);
                loadedAttacks = std::move(data);
            });
        });
    if (!combat_)
        tasks.emplace_back([&] {
            tryOptional([&] { loadedCombat = CombatArtwork::load(baseRom); });
        });
    if (!army_)
        tasks.emplace_back([&] {
            tryOptional([&] { loadedArmy = ArmyArtwork::load(baseRom); });
        });
    if (!avatars_)
        tasks.emplace_back([&] {
            tryOptional([&] { loadedAvatars = AvatarArtwork::load(baseRom); });
        });
    if (!icons_)
        tasks.emplace_back([&] {
            tryOptional([&] { loadedIcons = IconArtwork::load(baseRom); });
        });
    if (!categoryIcons_)
        tasks.emplace_back([&] {
            tryOptional([&] { loadedCategoryIcons = CategoryIcons::load(baseRom); });
        });
    if (!mapEdits_)
        tasks.emplace_back([&] {
            tryOptional([&] { loadedMapEdits = MapEdits::load(activeRom); });
        });
    if (!nameTables_)
        tasks.emplace_back([&] {
            tryOptional([&] { loadedNameTables.emplace(baseRom); });
        });
    if (!tools_)
        tasks.emplace_back([&] {
            tryOptional([&] { loadedTools = ToolSettings::load(baseRom); });
        });

    QtConcurrent::blockingMap(tasks, [](const std::function<void()> &fn) { fn(); });
    if (requiredError)
        std::rethrow_exception(requiredError);

    if (texts_.isEmpty() && !loadedTexts.isEmpty())
        texts_ = std::move(loadedTexts);
    if (!promotion_ && loadedPromotion)
        promotion_ = std::move(loadedPromotion);
    if (!shops_ && loadedShops)
        shops_ = std::move(loadedShops);
    if (!consumableEffects_ && loadedConsumableEffects)
        consumableEffects_ = std::move(loadedConsumableEffects);
    if (!encounters_ && loadedEncounters)
        encounters_ = std::move(loadedEncounters);
    if (!scenePrograms_ && loadedScenePrograms)
        scenePrograms_ = std::move(loadedScenePrograms);
    if (!sceneEvents_ && loadedSceneEvents)
        sceneEvents_ = std::move(loadedSceneEvents);
    if (!scenarios_ && loadedScenarios) {
        for (const auto &value : scenarioBattlefields_) {
            const auto row = value.toObject();
            loadedScenarios->setAuthoredScenario(row["key"].toInt(), row["name"].toString());
        }
        scenarios_ = std::move(loadedScenarios);
    }
    if (scenarios_ && sceneEvents_)
        scenarios_->setNewCampaign(!NewCampaign::settings(*sceneEvents_).isEmpty());
    if (!world_ && loadedWorld) {
        QSet<int> editableKeys;
        for (const auto &value : scenarioBattlefields_)
            editableKeys.insert(value.toObject()["key"].toInt());
        loadedWorld->setEditableSiteKeys(editableKeys);
        world_ = std::move(loadedWorld);
    }
    if (!storyRoutes_ && loadedStoryRoutes)
        storyRoutes_ = std::move(loadedStoryRoutes);
    if (!campaignMap_ && loadedCampaignMap)
        campaignMap_ = std::move(loadedCampaignMap);
    if (!training_ && loadedTraining)
        training_ = std::move(loadedTraining);
    if (!dialogues_ && loadedDialogues)
        dialogues_ = std::move(loadedDialogues);
    if (!animationSequences_ && loadedAnimSeqs)
        animationSequences_ = std::move(loadedAnimSeqs);
    if (!animationRoutes_ && loadedAnimRoutes)
        animationRoutes_ = std::move(loadedAnimRoutes);
    if (!animationOverrides_ && loadedAnimOverrides)
        animationOverrides_ = std::move(loadedAnimOverrides);
    if (!attacks_ && loadedAttacks) {
        QJsonObject names;
        names["0"] = "None";
        for (int id = 1; id < loadedAttacks->entries().size(); ++id)
            if (!contentDeleted("attacks", id))
                names[QString::number(id)] = AttackData::displayName(loadedAttacks->entry(id));
        catalog_["ACTION_NAMES"] = names;
        attacks_ = std::move(loadedAttacks);
    }
    if (!combat_ && loadedCombat)
        combat_ = std::move(loadedCombat);
    if (!army_ && loadedArmy)
        army_ = std::move(loadedArmy);
    if (!avatars_ && loadedAvatars)
        avatars_ = std::move(loadedAvatars);
    if (!icons_ && loadedIcons)
        icons_ = std::move(loadedIcons);
    if (!categoryIcons_ && loadedCategoryIcons)
        categoryIcons_ = std::move(loadedCategoryIcons);
    if (!mapEdits_ && loadedMapEdits)
        mapEdits_ = std::move(loadedMapEdits);
    if (!nameTables_ && loadedNameTables)
        nameTables_ = std::move(loadedNameTables);
    if (!tools_ && loadedTools)
        tools_ = std::move(loadedTools);
}
void Project::setCampaignMap(const QJsonObject &value) { loadCampaignMap(); campaignMap_->apply(value); }
void Project::loadMapEdits() {if(!mapEdits_)mapEdits_=MapEdits::load(rom());}
void Project::setMapEdits(const QJsonObject &value){loadMapEdits();mapEdits_->apply(value);}
void Project::applyMapDelta(const FieldEditDelta &delta, bool forward) {
    loadMapEdits(); mapEdits_->applyDelta(delta, forward);
}
void Project::setWorld(const QJsonObject &value) {
    loadWorld();
    world_->apply(value);
}
void Project::setScenarios(const QJsonObject &value) {
    loadScenarios();
    scenarios_->apply(value, classData());
}
QVector<int> Project::availableScenarioBattlefields() const {
    QVector<int> available;
    if (rom_.revision()) return available;
    QSet<int> assigned;
    for (const auto &value : scenarioBattlefields_)
        assigned.insert(value.toObject()["key"].toInt());
    for (int key = 1; key < ScenarioResources::keyCount; ++key)
        if (ScenarioResources::isNewKey(key) && !assigned.contains(key) &&
            !ScenarioResources::hasScenario(rom(),key)) available.append(key);
    for (int key : {10, 22, 35, 62}) {
        if (assigned.contains(key)) continue;
        if (ScenarioResources::row(rom(),key) == QByteArray::fromHex("000000000000ff0000") &&
            WorldResources::row(rom(),key) == QByteArray(12, 0)) available.append(key);
    }
    return available;
}
QString Project::scenarioName(int key) const {
    for (const auto &value : scenarioBattlefields_) {
        const auto row = value.toObject();
        if (row["key"].toInt() == key) return row["name"].toString();
    }
    return scenarios_ && scenarios_->entries().contains(key)
               ? scenarios_->scenario(key).name : QString("Scenario %1").arg(key);
}
void Project::setScenarioBattlefields(const QJsonArray &entries) {
    validateScenarioBattlefieldMetadata(entries);
    if (entries == scenarioBattlefields_) return;
    const auto oldScenarios = scenarios_ ? scenarios_->json() : QJsonObject{};
    const auto oldWorld = world_ ? world_->json() : QJsonObject{};
    const auto oldMap = mapEdits_ ? mapEdits_->json() : QJsonObject{};
    const auto originalWorld = world_ ? ScenarioWorld::load(rom()).json() : QJsonObject{};
    bool appendOnly=entries.size()>scenarioBattlefields_.size();
    for(int i=0;appendOnly&&i<scenarioBattlefields_.size();++i)
        appendOnly=entries[i]==scenarioBattlefields_[i];
    auto image = appendOnly ? rom().bytes() : rom_.bytes();
    for (int index=appendOnly?int(scenarioBattlefields_.size()):0;index<entries.size();++index) {
        const auto value=entries[index];
        const auto row = value.toObject(), snapshot = row["snapshot"].toObject();
        const int key = row["key"].toInt();
        // A snapshot in the opened ROM already owns its native resources.
        // Later edits baked into that ROM are its current starting point.
        if (originalScenarioBattlefields_.contains(value)) continue;
        auto working = Rom::fromBytes(image);
        image = MissionBattlefield::prepare(working, key, snapshot["units"].toObject());
        image = BattlefieldClone::apply(Rom::fromBytes(image), key, snapshot["art"].toObject());
    }
    auto next = *this;
    next.scenarioBattlefields_ = entries;
    next.battlefieldRom_ = Rom::fromBytes(rom_.serialize(image), rom_.sourcePath());
    next.scenarios_.reset(); next.world_.reset(); next.mapEdits_.reset();
    if (!oldScenarios.isEmpty()) {
        next.loadScenarios();
        auto rows = oldScenarios["scenarios"].toObject();
        const auto initial = next.scenarios_->json()["scenarios"].toObject();
        for (const auto &value : entries) {
            const auto row = value.toObject();
            const auto key = QString::number(row["key"].toInt());
            bool previouslyAssigned = false;
            for (const auto &prior : scenarioBattlefields_)
                previouslyAssigned |= prior.toObject()["key"] == row["key"];
            if (!previouslyAssigned) rows[key] = initial[key];
        }
        auto state = oldScenarios; state["scenarios"] = rows;
        next.scenarios_->apply(state, next.classData());
    }
    if (!oldWorld.isEmpty()) {
        next.loadWorld();
        auto rows = oldWorld["scenarios"].toObject();
        const auto initial = next.world_->json();
        const auto initialRows = initial["scenarios"].toObject();
        for (const auto &value : entries) {
            const auto row = value.toObject();
            const auto key = QString::number(row["key"].toInt());
            bool previouslyAssigned = false;
            for (const auto &prior : scenarioBattlefields_)
                previouslyAssigned |= prior.toObject()["key"] == row["key"];
            if (!previouslyAssigned) rows[key] = initialRows[key];
        }
        auto state = oldWorld; state["scenarios"] = rows;
        // Keep pre-existing edits to global town definitions while allowing
        // the clone materializer to establish any new baseline records.
        auto towns = QByteArray::fromHex(initial["towns"].toString().toLatin1());
        const auto before = QByteArray::fromHex(originalWorld["towns"].toString().toLatin1());
        const auto after = QByteArray::fromHex(oldWorld["towns"].toString().toLatin1());
        for (int at = 0; at < after.size(); at += 28)
            if (before.mid(at, 28) != after.mid(at, 28)) towns.replace(at, 28, after.mid(at, 28));
        state["towns"] = QString::fromLatin1(towns.toHex());
        next.world_->apply(state);
    }
    if (!oldMap.isEmpty()) { next.loadMapEdits(); next.mapEdits_->apply(oldMap); }
    *this = std::move(next);
}
void Project::createScenarioBattlefield(int targetKey, int sourceKey, const QString &mode,
                                        const QString &value) {
    if (!availableScenarioBattlefields().contains(targetKey))
        throw Error("Choose an unused battlefield slot");
    const auto name = value.trimmed();
    if (name.isEmpty() || name.size() > 120) throw Error("Enter a scenario name of 1–120 characters");
    if (mode != "exact" && mode != "mapOnly" && mode != "blank")
        throw Error("Choose how to create the battlefield");
    auto next = *this;
    next.loadScenarios(); next.loadWorld(); next.loadMapEdits();
    const auto rendered = next.mapEdits_->modified() ? next.mapEdits_->rebuild(next.rom()) : next.rom().bytes();
    auto sourceScenarios=*next.scenarios_;
    // New Campaign clears active deployments but retains their templates for
    // an explicit "Copy map and squads" operation, including after ROM reopen.
    if(mode=="exact"&&next.sceneEvents_) {
        const auto templates=NewCampaign::settings(*next.sceneEvents_)["templates"].toObject()["scenarios"].toObject();
        if(templates.contains(QString::number(sourceKey))) {
            auto json=sourceScenarios.json();auto rows=json["scenarios"].toObject();
            rows[QString::number(sourceKey)]=templates[QString::number(sourceKey)];json["scenarios"]=rows;
            sourceScenarios.apply(json,next.classData());
        }
    }
    const auto units = MissionBattlefield::capture(next.rom(), sourceScenarios, *next.world_, sourceKey, mode);
    QVector<int> pointRows;
    for (const auto &value : units["pointRows"].toArray()) pointRows.append(value.toInt());
    const auto art = BattlefieldClone::capture(Rom::fromBytes(rendered), sourceKey, mode == "blank", pointRows);
    auto entries = next.scenarioBattlefields_;
    entries.append(QJsonObject{{"key", targetKey}, {"source", sourceKey}, {"mode", mode}, {"name", name},
                              {"snapshot", QJsonObject{{"art", art}, {"units", units}}}});
    next.setScenarioBattlefields(entries);
    *this = std::move(next);
}
void Project::setConsumableEffects(const QJsonObject &value) {
    loadConsumableEffects();
    consumableEffects_->apply(value);
}
void Project::editConsumableEffect(const QString &key, const QJsonObject &value,
                                   bool updateHealingDescription) {
    auto next = *this;
    next.loadConsumableEffects();
    next.consumableEffects_->setModel(key, value);
    const int id = key == "healLeaf" ? 1 : key == "healSeed" ? 2 : key == "healPack" ? 3 : 0;
    if (id && updateHealingDescription) {
        next.loadTexts();
        auto &bank = next.texts_["consumables"];
        auto &bytes = bank.entries[id].bytes;
        const auto text = QString::fromLatin1(bytes);
        const QRegularExpression amount("(?<![0-9])[0-9]{1,3}(?=HP\\b)");
        auto matches = amount.globalMatch(text);
        if (!matches.hasNext())
            throw Error("Description has no HP amount to update. Edit the description or disable "
                        "automatic description updates.");
        const auto match = matches.next();
        if (matches.hasNext())
            throw Error("Description has multiple HP amounts. Edit it directly or disable "
                        "automatic description updates.");
        bytes.replace(match.capturedStart(), match.capturedLength(),
                      QByteArray::number(value["magnitude"].toInt()).rightJustified(3, '0'));
        bank.validateRuntimeSize();
    }
    *this = std::move(next);
}
void Project::setPromotion(const QJsonObject &value) {
    loadPromotion();
    promotion_->apply(value);
}
void Project::setDayNightTransforms(const QJsonObject &value) {
    dayNightTransforms_ = DayNightTransforms::fromJson(value, int(records(Table::Classes).size()));
}
void Project::setDayNightTransforms(const DayNightTransforms &value) {
    value.validate(int(records(Table::Classes).size()));
    dayNightTransforms_ = value;
}
void Project::setText(const QString &kind, int id, const QString &text) {
    loadTexts();
    if (!texts_.contains(kind))
        throw Error("Unknown description bank");
    texts_[kind].setText(id, text);
}
void Project::replaceTextBytes(const QString &kind, int id, const QByteArray &bytes) {
    loadTexts();
    if (!texts_.contains(kind) || id < 0 || id >= texts_[kind].entries.size() ||
        bytes.contains("\r\n"))
        throw Error("Invalid description record");
    texts_[kind].entries[id].bytes = bytes;
}
BodyAnimationData::Pointer Project::bodyAnimationData() {
    loadAnimationRoutes(); loadAnimationOverrides();
    validateAnimationAssignments();
    QMap<int,AnimationDescriptor> descriptors;
    for(auto it=animationSequences_->groups().cbegin();it!=animationSequences_->groups().cend();++it)descriptors[it.key()]=it->descriptor;
    auto routes = *animationRoutes_;
    routes.setPrivatePoses(privatePoseMappings());
    QMap<int,int> aliases;
    if(attacks_) for(int id=159;id<attacks_->entries().size();++id) aliases[id]=attacks_->entry(id).animation;
    return std::make_shared<const BodyAnimationData>(
        classData(), std::move(routes), *animationOverrides_, std::move(descriptors), itemData(), aliases);
}
void Project::loadAnimationSequences() {
    if(!animationSequences_)animationSequences_=AnimationSequences::load(rom_);
}
void Project::setAnimationSequences(const QJsonObject &object) {
    loadAnimationOverrides();
    setPrivateAnimationState(object, animationOverrides_->json());
}
void Project::loadAnimationRoutes() {
    if (!animationRoutes_) {
        loadAnimationSequences();
        const auto routes = AnimationRoutes::load(rom_);
        BodyVisualPolicyImage::validate(rom_, routes);
        BodySelectionImage::validate(rom_, routes.privatePoses());
        PoseRuntimeImage::validate(rom_, routes.privatePoses(), animationSequences_->sourceRequiresWideStates(), routes.hasBodyPolicies());
        animationRoutes_ = animationSequences_->baseRoutes(routes);
    }
}
void Project::setAnimationRoutes(const QJsonObject &object) {
    loadAnimationRoutes();
    auto next = *animationRoutes_;
    next.apply(object);
    const auto count = records(Table::Classes).size();
    for (auto it = next.edits().cbegin(); it != next.edits().cend(); ++it)
        if (it.key() >= count)
            throw Error("Animation assignment selects a class outside this project");
    for (int id : next.pending())
        if (id >= count)
            throw Error("Pending animation class is outside this project");
    for (int id = originalClasses_ ? int(originalClasses_->entries().size()) : count; id < count;
         ++id)
        if (!next.pending().contains(id))
            next.entry(id);
    animationSequences_->validate(next,count);
    animationRoutes_ = std::move(next);
}
void Project::loadAnimationOverrides() {
    if(!animationOverrides_)
        animationOverrides_=AnimationOverrides::load(rom_,originalClasses_.value_or(ClassData{}),AnimationRoutes::load(rom_));
}
void Project::setAnimationOverrides(const QJsonObject &object) {
    loadAnimationRoutes();
    setPrivateAnimationState(animationSequences_->json(), object);
}
void Project::importLegacyAnimationOverrides(const QJsonObject &object) {
    const auto payload=object["patches"].toObject().value("combatAnimationOverrides");
    if(payload.isNull()||payload.isUndefined())return;
    if(!payload.isObject())throw Error("Invalid browser combat animation overrides");
    loadAnimationOverrides();loadAnimationRoutes();auto next=*animationOverrides_;
    next.importLegacy(payload.toObject(),object["version"].toInt(),rom_,classData(),*animationRoutes_);
    animationOverrides_=std::move(next);
}
void Project::loadCombatArtwork() {
    if (!combat_)
        combat_ = CombatArtwork::load(rom_);
}
void Project::setCombatArtwork(const QJsonObject &value) {
    loadCombatArtwork();
    combat_->apply(value);
}
void Project::importLegacyCombatArtwork(const QJsonObject &object) {
    const auto art = object["patches"].toObject().value("art");
    if (art.isNull() || art.isUndefined()) return;
    if (!art.isObject()) throw Error("Invalid imported art");
    if (art.toObject().contains("animations")) {loadCombatArtwork(); combat_->importLegacy(art.toObject());}
}
void Project::loadArmyArtwork() {
    if(!army_)army_=ArmyArtwork::load(rom_);
}
void Project::setArmyArtwork(const QJsonObject &value) {
    loadArmyArtwork();
    auto next = *army_;
    next.apply(value);
    auto classes = classData();
    next.applyRoutes(classes);
    army_ = std::move(next);
}
void Project::importLegacyArmyArtwork(const QJsonObject &object) {
    const auto art = object["patches"].toObject().value("art");
    if (art.isNull() || art.isUndefined())
        return;
    if (!art.isObject())
        throw Error("Invalid imported art");
    if(art.toObject().contains("armySprites")) {loadArmyArtwork();army_->importLegacy(art.toObject());}
}
void Project::loadAvatarArtwork() {
    if(!avatars_)avatars_=AvatarArtwork::load(rom_);
}
void Project::setAvatarArtwork(const QJsonObject &value) {
    loadAvatarArtwork();avatars_->apply(classData(),value);
}
void Project::importLegacyAvatarArtwork(const QJsonObject &object) {
    const auto art=object["patches"].toObject().value("art");
    if(art.isNull() || art.isUndefined())return;
    if(!art.isObject())throw Error("Invalid imported art");
    if(art.toObject().contains("avatars")) {
        const auto rows = art.toObject().value("avatars");
        if (!avatars_ && rows.isObject() && rows.toObject().isEmpty()) return;
        loadAvatarArtwork();avatars_->importLegacy(classData(),art.toObject());
    }
}
void Project::loadCategoryIcons() {
    if (!categoryIcons_)
        categoryIcons_ = CategoryIcons::load(rom_);
}
void Project::setCategoryIcons(const QJsonObject &value) {
    loadCategoryIcons();
    categoryIcons_->apply(value);
}
void Project::loadIconArtwork() {
    if(!icons_)icons_=IconArtwork::load(rom_);
}
void Project::setIconArtwork(const QJsonObject &value) {
    loadIconArtwork();icons_->apply(value);
}
void Project::importLegacyIconArtwork(const QJsonObject &object) {
    const auto art=object["patches"].toObject().value("art");
    if(art.isNull() || art.isUndefined())return;
    if(!art.isObject())throw Error("Invalid imported art");
    if(art.toObject().contains("icons")) {
        loadIconArtwork();icons_->importLegacy(art.toObject());
    }
}
QJsonObject Project::manifest() const {
    auto result = retained_;
    result["format"] = "LordlyCaliberProject";
    result["version"] = 1;
    result["editorVersion"] = QStringLiteral(LORDLY_VERSION);
    result["sourceSha256"] = QString::fromLatin1(runtimeRom().sha256Hex());
    result["sourcePath"] = rom_.sourcePath();
    QJsonObject edits;
    for (const auto &[table, records] : tables_) {
        QJsonObject rows;
        for (const auto &r : records)
            if (r.original != r.bytes)
                rows[QString::number(r.id)] = QString::fromLatin1(r.bytes.toHex());
        edits[tableKey(table)] = rows;
    }
    result["records"] = edits;
    if (attacks_ && attacks_->modified()) result["attacks"] = attacks_->json();
    else result.remove("attacks");
    if (!rom_.revision() && movementTypes_.modified()) result["movementTypes"] = movementTypes_.json();
    else result.remove("movementTypes");
    if (originalItems_ && weaponTypes_.names() != originalItems_->weaponTypes().names())
        result["weaponTypes"] = weaponTypes_.names();
    else result.remove("weaponTypes");
    result["spriteLibrary"] = sprites_.json();
    if (categoryIcons_ && categoryIcons_->modified())
        result["categoryIcons"] = categoryIcons_->json();
    else
        result.remove("categoryIcons");
    if(icons_ && (icons_->modified() || legacy_["patches"].toObject()["art"].toObject().contains("icons")))
        result["iconArtwork"]=icons_->json();
    else result.remove("iconArtwork");
    if(avatars_ && (avatars_->modified() || legacy_["patches"].toObject()["art"].toObject().contains("avatars")))
        result["avatarArtwork"]=avatars_->json();
    else result.remove("avatarArtwork");
    if(army_ && (army_->modified() || legacy_["patches"].toObject()["art"].toObject().contains("armySprites")))
        result["armyArtwork"]=army_->json();
    else result.remove("armyArtwork");
    if (combat_ && (combat_->modified() || legacy_["patches"].toObject()["art"].toObject().contains("animations")))
        result["combatArtwork"] = combat_->json();
    else result.remove("combatArtwork");
    if (animationRoutes_ && (animationRoutes_->modified() || !addedClasses_.isEmpty())) result["animationRoutes"]=animationRoutes_->json();
    else result.remove("animationRoutes");
    if(animationOverrides_&&(animationOverrides_->modified()||legacy_["patches"].toObject().contains("combatAnimationOverrides")))result["animationOverrides"]=animationOverrides_->json();
    else result.remove("animationOverrides");
    if(animationSequences_&&(animationSequences_->modified()||legacyAnimationSequencesImported_))result["animationSequences"]=animationSequences_->json();
    else result.remove("animationSequences");
    QJsonArray newItems;
    for (int i = 0; i < addedItems_.size(); ++i) {
        const auto &a = addedItems_[i];
        const int id = int(originalItems_->entries().size()) + i;
        newItems << QJsonObject{
            {"record", QString::fromLatin1(a.record.toHex())},
            {"name", QString::fromLatin1(a.name.toHex())},
            {"description", QString::fromLatin1(texts_["items"].entries[id].original.toHex())}};
    }
    if (newItems.isEmpty())
        result.remove("addedItems");
    else
        result["addedItems"] = newItems;
    QJsonObject itemNames;
    for (auto it = itemNames_.begin(); it != itemNames_.end(); ++it)
        itemNames[QString::number(it.key())] = QString::fromLatin1(it.value().toHex());
    if (itemNames.isEmpty())
        result.remove("itemNames");
    else
        result["itemNames"] = itemNames;
    QJsonArray additions;
    for (int i = 0; i < addedClasses_.size(); ++i) {
        const auto &asset = addedClasses_[i];
        const auto id = int(originalClasses_->entries().size()) + i;
        additions << QJsonObject{
            {"record", QString::fromLatin1(asset.record.toHex())},
            {"appearance", QString::fromLatin1(asset.appearance.toHex())},
            {"fieldSpriteSlot", asset.fieldSpriteSlot},
            {"namedAlias", asset.namedAlias},
            {"name", QString::fromLatin1(asset.name.toHex())},
            {"description",
             QString::fromLatin1(
                 texts_["classes"].entries[classDescriptionIndex(id)].original.toHex())}};
    }
    if (additions.isEmpty())
        result.remove("addedClasses");
    else
        result["addedClasses"] = additions;
    if (deletedContent_.isEmpty() && readDeletedContent(rom_).isEmpty()) result.remove("deletedContent");
    else result["deletedContent"]=deletedContent_;
    QJsonObject replaced;
    for (auto it=replacedClassAssets_.begin();it!=replacedClassAssets_.end();++it)
        replaced[QString::number(it.key())]=QJsonObject{{"name",QString::fromLatin1(it->name.toHex())},{"appearance",QString::fromLatin1(it->appearance.toHex())},{"fieldSpriteSlot",it->fieldSpriteSlot},{"namedAlias",it->namedAlias}};
    if (replaced.isEmpty()) result.remove("replacedClassAssets");else result["replacedClassAssets"]=replaced;
    if (personalNames_) result["personalNames"] = personalNames_->json();
    else result.remove("personalNames");
    if (nameTables_ && nameTables_->modified()) result["nameTables"]=nameTables_->json();
    else result.remove("nameTables");
    QJsonObject names;
    for (auto it = classNames_.begin(); it != classNames_.end(); ++it)
        names[QString::number(it.key())] = QString::fromLatin1(it.value().toHex());
    if (names.isEmpty())
        result.remove("classNames");
    else
        result["classNames"] = names;
    QJsonObject descriptions;
    for (auto bank = texts_.begin(); bank != texts_.end(); ++bank) {
        QJsonObject rows;
        for (int i = 0; i < bank->entries.size(); ++i)
            if (bank->entries[i].bytes != bank->entries[i].original)
                rows[QString::number(i)] = QString::fromLatin1(bank->entries[i].bytes.toHex());
        if (!rows.isEmpty())
            descriptions[bank.key()] = rows;
    }
    result["descriptions"] = descriptions;
    if (promotion_ && promotion_->modified())
        result["promotion"] = promotion_->json();
    else
        result.remove("promotion");
    if (dayNightTransforms_.modified())
        result["dayNightTransforms"] = dayNightTransforms_.json();
    else
        result.remove("dayNightTransforms");
    if (!legacy_.isEmpty()) {
        auto legacy = legacy_;
        auto patches = legacy["patches"].toObject();
        // The canonical library carries these pixels, including deletion intent.
        // Retaining a second raw-RGBA copy can exceed the project size budget.
        patches.remove("spriteLibrary");
        legacy["patches"] = patches;
        result["legacyImport"] = legacy;
    }
    if (shops_ &&
        (shops_->modified() || !legacy_["patches"].toObject()["shops"].toObject().isEmpty() ||
         legacy_["rebuild_owners"].toObject()["shop_memberships"].toBool()))
        result["shops"] = shops_->json();
    else
        result.remove("shops");
    if (tools_ &&
        (tools_->modified() ||
         legacy_["patches"].toObject()["tools"].toObject().contains("experience-size-scale") ||
         legacy_["rebuild_owners"].toObject().contains("experience_scale_percent") ||
         legacy_["patches"].toObject()["tools"].toObject().contains("cf-army-counter") ||
         legacy_["rebuild_owners"].toObject().contains("chaos_frame_counter") ||
         legacy_["patches"].toObject()["tools"].toObject().contains("character-card-luck") ||
         legacy_["patches"].toObject()["tools"].toObject().contains("squad-menu-alignment") ||
         legacy_["rebuild_owners"].toObject().contains("character_card_luck") ||
         legacy_["rebuild_owners"].toObject().contains("squad_menu_alignment") ||
         legacy_["patches"].toObject()["tools"].toObject().contains("high-attack-streamsplit") ||
         legacy_["rebuild_owners"].toObject().contains("high_attack_streamsplit")))
        result["tools"] = tools_->json();
    else
        result.remove("tools");
    if (consumableEffects_ &&
        (consumableEffects_->modified() ||
         !legacy_["patches"].toObject()["consumableEffects"].toObject().isEmpty()))
        result["consumableEffects"] = consumableEffects_->json();
    else
        result.remove("consumableEffects");
    if (encounters_ && (encounters_->modified() ||
                        !legacy_["patches"].toObject()["creatureDrops"].toObject().isEmpty() ||
                        !legacy_["patches"].toObject()["neutral_encounters"].toObject().isEmpty() ||
                        !legacy_["patches"].toObject()["neutral_global_rate"].toObject().isEmpty()))
        result["encounters"] = encounters_->json();
    else
        result.remove("encounters");
    const auto oldPatches = legacy_["patches"].toObject();
    if (scenarios_ &&
        (scenarios_->modified() || oldPatches["scenario"].isObject() ||
         oldPatches["squadOverrides"].isObject() || oldPatches["squad_overrides"].isObject()))
        result["scenarios"] = scenarios_->json();
    else
        result.remove("scenarios");
    if (scenarioBattlefields_.isEmpty()) result.remove("scenarioBattlefields");
    else result["scenarioBattlefields"] = scenarioBattlefields_;
    if(training_ && training_->modified()) result["training"]=training_->json();
    else result.remove("training");
    if (world_ && (world_->modified() || oldPatches["scenario"].isObject()))
        result["world"] = world_->json();
    else
        result.remove("world");
    if(campaignMap_ && campaignMap_->changedNodes()) result["campaignMap"]=campaignMap_->json();
    else result.remove("campaignMap");
    if(mapEdits_ && mapEdits_->modified())result["mapEdits"]=mapEdits_->json();
    else result.remove("mapEdits");
    if (dialogues_ && (dialogues_->modified() || oldPatches["cutscenes"].isObject()))
        result["dialogues"] = dialogues_->json();
    else
        result.remove("dialogues");
    if (scenePrograms_ && (scenePrograms_->modified() || legacyScenesImported_))
        result["scenePrograms"] = scenePrograms_->json();
    else
        result.remove("scenePrograms");
    if (sceneEvents_ && (sceneEvents_->modified() || legacyScenesImported_))
        result["sceneEvents"] = sceneEvents_->json();
    else
        result.remove("sceneEvents");
    if (legacyScenesImported_)
        result["legacySceneImportVersion"] = 1;
    else
        result.remove("legacySceneImportVersion");
    return result;
}
void Project::loadScenePrograms() {
    if (!scenePrograms_)
        scenePrograms_ = ScenePrograms::load(rom_);
}
void Project::setScenePrograms(const QJsonObject &value) {
    loadScenePrograms();
    auto next = *scenePrograms_;
    next.apply(value);
    bool removed = false;
    for (const auto &scene : scenePrograms_->authoredScenes())
        removed |= !next.authoredScenes().contains(scene.id);
    if (removed && !sceneEvents_)
        sceneEvents_ = SceneEvents::load(rom_);
    if (sceneEvents_)
        sceneEvents_->validate(next);
    scenePrograms_ = std::move(next);
}
void Project::loadSceneEvents() {
    loadScenePrograms();
    if (!sceneEvents_)
        sceneEvents_ = SceneEvents::load(rom_);
    if(scenarios_)scenarios_->setNewCampaign(!NewCampaign::settings(*sceneEvents_).isEmpty());
}
void Project::setSceneEvents(const QJsonObject &value) {
    loadSceneEvents();
    sceneEvents_->apply(value, *scenePrograms_);
    if(scenarios_)scenarios_->setNewCampaign(!NewCampaign::settings(*sceneEvents_).isEmpty());
}
void Project::loadDialogues() {
    if (!dialogues_)
        dialogues_ = Dialogues::load(rom_);
}
void Project::setDialogues(const QJsonObject &value) {
    loadDialogues();
    dialogues_->apply(value);
}
void Project::setCodePatches(const QJsonArray &patches) {
    validateUserPatches(patches);
    if (patches.isEmpty()) retained_.remove("codePatches");
    else retained_["codePatches"] = patches;
}
void Project::setAgentActivity(const QJsonArray &activity) {
    if (activity.isEmpty())
        retained_.remove("agentActivity");
    else
        retained_["agentActivity"] = activity;
}
void Project::applyManifest(const QJsonObject &object, SourcePolicy sourcePolicy) {
    if (object.contains("agentActivity"))
        validateAgentActivity(object["agentActivity"]);
    if (object.contains("codePatches")) validateUserPatches(object["codePatches"]);
    const QString savedEditorVersion = object.value("editorVersion").toString().trimmed();
    if (object.value("format") != "LordlyCaliberProject")
        throw Error("Unsupported native project format");
    const int formatVersion = object.value("version").toInt();
    if (formatVersion != 1) {
        if (formatVersion > 1) {
            const QString savedBy =
                savedEditorVersion.isEmpty()
                    ? QString()
                    : QString(" (saved by Lordly Caliber %1)").arg(savedEditorVersion);
            throw Error(
                QString("This project uses format version %1%2, which is newer than this build (%3). "
                        "Update Lordly Caliber to open it.")
                    .arg(formatVersion)
                    .arg(savedBy, QStringLiteral(LORDLY_VERSION)));
        }
        throw Error("Unsupported native project format");
    }
    const auto sourceHash = object.value("sourceSha256").toString().toLatin1().toLower();
    if (sourceHash.size() != 64 || QByteArray::fromHex(sourceHash).toHex() != sourceHash)
        throw Error("Invalid project source ROM fingerprint");
    // An explicit import changes only source identity policy. All data validation
    // still runs on a candidate, so a failed import cannot replace the open project.
    if (sourcePolicy == SourcePolicy::RequireMatch && sourceHash != runtimeRom().sha256Hex())
        throw Error("Project requires a different source ROM");
    if (!object.value("records").isObject())
        throw Error("Project records must be an object");
    auto candidate = Project::fromRom(runtimeRom(), catalog_);
    if (!savedEditorVersion.isEmpty()) {
        const auto savedVer = QVersionNumber::fromString(savedEditorVersion);
        const auto currentVer = QVersionNumber::fromString(QStringLiteral(LORDLY_VERSION));
        if (!savedVer.isNull() && !currentVer.isNull() &&
            QVersionNumber::compare(savedVer, currentVer) > 0) {
            candidate.importWarnings_
                << QString("This project was saved by Lordly Caliber %1, which is newer than this "
                           "build (%2). Update to the latest release to avoid missing features or "
                           "incompatibilities.")
                       .arg(savedEditorVersion, QStringLiteral(LORDLY_VERSION));
        }
    }
    if (object.contains("scenarioBattlefields")) {
        if (!object["scenarioBattlefields"].isArray()) throw Error("Invalid custom battlefield directory");
        candidate.setScenarioBattlefields(object["scenarioBattlefields"].toArray());
    }
    const auto inheritedDeleted=candidate.deletedContent_;candidate.deletedContent_={};
    if (attacks_) candidate.loadAttacks();
    if (object.contains("attacks")) {
        if (!object["attacks"].isObject()) throw Error("Attacks must be an object");
        candidate.setAttacks(object["attacks"].toObject());
    }
    if (object.contains("movementTypes")) {
        if (!object["movementTypes"].isObject()) throw Error("Movement types must be an object");
        candidate.setMovementTypes(object["movementTypes"].toObject());
    }
    if (object.contains("weaponTypes")) {
        if (!object["weaponTypes"].isObject()) throw Error("Weapon types must be an object");
        candidate.setWeaponTypes(object["weaponTypes"].toObject());
    }
    if (!texts_.isEmpty())
        candidate.loadTexts();
    if (promotion_)
        candidate.loadPromotion();
    if (shops_)
        candidate.loadShops();
    if (consumableEffects_)
        candidate.loadConsumableEffects();
    if (tools_)
        candidate.loadTools();
    if(icons_)candidate.loadIconArtwork();
    if (categoryIcons_)
        candidate.loadCategoryIcons();
    if(avatars_)candidate.loadAvatarArtwork();
    if(army_)candidate.loadArmyArtwork();
    if (encounters_)
        candidate.loadEncounters();
    if (scenarios_)
        candidate.loadScenarios();
    if(training_) candidate.loadTraining();
    if (world_)
        candidate.loadWorld();
    if(mapEdits_)candidate.loadMapEdits();
    if (dialogues_)
        candidate.loadDialogues();
    if (scenePrograms_)
        candidate.loadScenePrograms();
    if (object.contains("addedClasses") && !object["addedClasses"].isArray())
        throw Error("Added classes must be an array");
    QMap<int,int> legacyClassTemplates;
    const auto restoreClassLookups = [&](const QJsonObject &row, ClassAsset &asset, int id,
                                         bool reused) {
        legacyClassTemplates.remove(id);
        const int alias = row.value("namedAlias").toInt(0);
        if (row.contains("namedAlias") && (row["namedAlias"].toInt(-1) < 0 || alias > 255))
            throw Error("Invalid saved promotion class alias");
        asset.namedAlias = quint8(alias);
        if (row.contains("fieldSpriteSlot")) {
            const int slot = row["fieldSpriteSlot"].toInt(-1);
            if (slot < 0 || slot > 80)
                throw Error("Invalid saved squad leader sprite slot");
            asset.fieldSpriteSlot = quint8(slot);
            return;
        }
        // Older copies retained the template's original name pointer, including
        // when the user edited the clone's displayed name or gameplay fields.
        if (asset.record.size() != 72) return; // The class validator reports the malformed record.
        const auto &originals = candidate.originalClasses_->entries();
        const auto pointer = u32(asset.record, 0);
        if (!reused && !pointer && asset.appearance == originals[5].appearance) {
            asset.fieldSpriteSlot = originals[5].fieldSpriteSlot; // Blank-class starter visuals.
            return;
        }
        QSet<int> spriteSlots;
        QVector<int> matches;
        int best = 0;
        for (int sourceId = 1; sourceId < originals.size(); ++sourceId) {
            const auto &source = originals[sourceId];
            // Reusing an ID retained its former name pointer. Only the
            // remaining record bytes identify the replacement's template.
            const bool sameRecord = source.record.sliced(4) == asset.record.sliced(4);
            if (reused ? !sameRecord : u32(source.record, 0) != pointer) continue;
            const int rank = 1 + int(source.appearance == asset.appearance) +
                             2 * int(sameRecord);
            if (rank < best) continue;
            if (rank > best) {
                matches.clear();
                spriteSlots.clear();
                best = rank;
            }
            matches.append(sourceId);
            spriteSlots.insert(source.fieldSpriteSlot);
        }
        if (matches.size() == 1) {
            legacyClassTemplates[id] = matches.first();
            if (!row.contains("namedAlias")) asset.namedAlias = originals[matches.first()].namedAlias;
        }
        if (spriteSlots.size() == 1)
            asset.fieldSpriteSlot = quint8(*spriteSlots.begin());
        else
            candidate.importWarnings_ << QString("Could not identify the original field sprite for %1 in this older project.").arg(decodeText(asset.name));
    };
    for (const auto &value : object["addedClasses"].toArray()) {
        if (!value.isObject())
            throw Error("Invalid added class");
        const auto row = value.toObject();
        auto raw = [&](const QString &field) {
            const auto hex = row[field].toString().toLatin1();
            const auto bytes = QByteArray::fromHex(hex);
            if (!row[field].isString() || bytes.toHex() != hex.toLower())
                throw Error("Invalid added class " + field);
            return bytes;
        };
        ClassAsset asset{raw("record"), raw("appearance"), raw("name"), 0};
        restoreClassLookups(row, asset, candidate.records(Table::Classes).size(), false);
        candidate.appendClassAsset(asset, raw("description"), 0);
    }
    if (object.contains("addedItems") && !object["addedItems"].isArray())
        throw Error("Added items must be an array");
    for (const auto &value : object["addedItems"].toArray()) {
        const auto row = value.toObject();
        auto raw = [&](const QString &key) {
            const auto hex = row[key].toString().toLatin1(), bytes = QByteArray::fromHex(hex);
            if (!row[key].isString() || bytes.toHex() != hex.toLower())
                throw Error("Invalid added item " + key);
            return bytes;
        };
        candidate.appendItemAsset({raw("record"), raw("name")}, raw("description"));
    }
    if (object.contains("itemNames") && !object["itemNames"].isObject())
        throw Error("Item names must be an object");
    const auto itemNames = object["itemNames"].toObject();
    for (auto it = itemNames.begin(); it != itemNames.end(); ++it) {
        bool ok = false;
        const int id = it.key().toInt(&ok);
        const auto hex = it.value().toString().toLatin1(), bytes = QByteArray::fromHex(hex);
        if (!ok || !it.value().isString() || bytes.toHex() != hex.toLower())
            throw Error("Invalid item name");
        candidate.setItemNameBytes(id, bytes);
    }
    auto edits = object.value("records").toObject();
    for (auto it = edits.begin(); it != edits.end(); ++it) {
        Table table;
        if (it.key() == "classes")
            table = Table::Classes;
        else if (it.key() == "items")
            table = Table::Items;
        else if (it.key() == "consumables")
            table = Table::Consumables;
        else
            throw Error("Unsupported project record type: " + it.key());
        if (!it.value().isObject())
            throw Error("Project record table must be an object");
        const auto rows = it.value().toObject();
        for (auto row = rows.begin(); row != rows.end(); ++row) {
            bool ok = false;
            int id = row.key().toInt(&ok);
            if (!ok)
                throw Error("Invalid project record ID");
            auto text = row.value().toString().toLatin1();
            auto bytes = QByteArray::fromHex(text);
            if (text.toLower() != bytes.toHex())
                throw Error("Invalid project record bytes");
            // Name addresses belong to the source ROM's allocations, not to the
            // authored stats. Keep the destination's address; names are imported
            // separately below and allocated normally during export.
            if (sourcePolicy == SourcePolicy::ImportIntoCurrentRom &&
                bytes.size() == candidate.record(table, id).bytes.size())
                bytes.replace(0, 4, candidate.record(table, id).original.first(4));
            candidate.replaceBytes(table, id, bytes);
        }
    }
    const auto replacements=object["replacedClassAssets"].toObject();
    for (auto it=replacements.begin();it!=replacements.end();++it) {
        bool ok;const int id=it.key().toInt(&ok);const auto row=it.value().toObject();
        if (!ok || id<165 || id>=candidate.records(Table::Classes).size()) throw Error("Invalid reused class ID");
        auto asset=candidate.classAsset(id);
        asset.name=QByteArray::fromHex(row["name"].toString().toLatin1());
        asset.appearance=QByteArray::fromHex(row["appearance"].toString().toLatin1());asset.namedAlias=0;
        asset.record=candidate.record(Table::Classes,id).bytes;
        restoreClassLookups(row,asset,id,true);
        auto data=candidate.classData();data.set(id,asset);
        candidate.replacedClassAssets_[id]=asset;candidate.setClassNameBytes(id,asset.name);
    }
    if (object.contains("classNames") && !object["classNames"].isObject())
        throw Error("Class names must be an object");
    const auto names = object["classNames"].toObject();
    for (auto it = names.begin(); it != names.end(); ++it) {
        bool ok = false;
        const auto id = it.key().toInt(&ok);
        const auto text = it.value().toString().toLatin1();
        const auto bytes = QByteArray::fromHex(text);
        if (!ok || !it.value().isString() || text.toLower() != bytes.toHex())
            throw Error("Invalid saved class name");
        candidate.setClassNameBytes(id, bytes);
    }
    if (object.contains("personalNames")) candidate.setPersonalNames(object["personalNames"].toObject());
    if (object.contains("nameTables")) candidate.setNameTables(object["nameTables"].toObject());
    else if (nameTables_) candidate.loadNameTables();
    candidate.retained_ = object;
    for (auto &bank : candidate.texts_)
        for (auto &entry : bank.entries)
            entry.bytes = entry.original;
    if (object.contains("descriptions") && !object["descriptions"].isObject())
        throw Error("Project descriptions must be an object");
    const auto descriptions = object.value("descriptions").toObject();
    for (auto bank = descriptions.begin(); bank != descriptions.end(); ++bank) {
        if (!bank.value().isObject())
            throw Error("Description bank must be an object");
        const auto rows = bank.value().toObject();
        for (auto row = rows.begin(); row != rows.end(); ++row) {
            bool ok = false;
            int id = row.key().toInt(&ok);
            auto hex = row.value().toString().toLatin1();
            auto bytes = QByteArray::fromHex(hex);
            if (!ok || !row.value().isString() || bytes.toHex() != hex.toLower())
                throw Error("Invalid saved description bytes");
            candidate.replaceTextBytes(bank.key(), id, bytes);
        }
    }
    candidate.legacy_ = object.value("legacyImport").toObject();
    if (object.contains("categoryIcons")) {
        if (!object["categoryIcons"].isObject())
            throw Error("Invalid saved category icons");
        candidate.setCategoryIcons(object["categoryIcons"].toObject());
    }
    if(object.contains("iconArtwork")) {
        if(!object["iconArtwork"].isObject())throw Error("Invalid saved icon artwork");
        candidate.setIconArtwork(object["iconArtwork"].toObject());
    } else candidate.importLegacyIconArtwork(candidate.legacy_);
    if(object.contains("avatarArtwork")) {
        if(!object["avatarArtwork"].isObject())throw Error("Invalid saved portrait artwork");
        candidate.setAvatarArtwork(object["avatarArtwork"].toObject());
    } else candidate.importLegacyAvatarArtwork(candidate.legacy_);
    if(object.contains("armyArtwork")) {
        if(!object["armyArtwork"].isObject())throw Error("Invalid saved Army artwork");
        candidate.setArmyArtwork(object["armyArtwork"].toObject());
    } else candidate.importLegacyArmyArtwork(candidate.legacy_);
    const bool crossRomImport = sourcePolicy == SourcePolicy::ImportIntoCurrentRom;
    if (object.contains("combatArtwork")) {
        if (!object["combatArtwork"].isObject()) throw Error("Invalid saved combat artwork");
        if (crossRomImport) {
            try {
                candidate.setCombatArtwork(object["combatArtwork"].toObject());
            } catch (const Error &e) {
                candidate.combat_.reset();
                candidate.retained_.remove("combatArtwork");
                candidate.importWarnings_
                    << QString("Skipped saved combat artwork because it did not match this ROM "
                               "(%1). All other project edits were imported.")
                           .arg(QString::fromUtf8(e.what()));
            }
        } else {
            candidate.setCombatArtwork(object["combatArtwork"].toObject());
        }
    } else
        candidate.importLegacyCombatArtwork(candidate.legacy_);
    if (!crossRomImport && object.contains("animationSequences")) {
        if(!object["animationSequences"].isObject())throw Error("Invalid saved private animation sequences");
        candidate.loadAnimationSequences();candidate.animationSequences_->apply(object["animationSequences"].toObject());
        candidate.legacyAnimationSequencesImported_ = true;
    }
    if (object.contains("animationRoutes")) {
        if (!object["animationRoutes"].isObject())
            throw Error("Invalid saved animation routes");
        if (crossRomImport) {
            try {
                candidate.loadAnimationRoutes();
                auto next = *candidate.animationRoutes_;
                next.apply(object["animationRoutes"].toObject(), true);
                const auto count = candidate.records(Table::Classes).size();
                for (auto it = next.edits().cbegin(); it != next.edits().cend(); ++it)
                    if (it.key() >= count)
                        throw Error("Animation assignment selects a class outside this project");
                for (int id : next.pending())
                    if (id >= count)
                        throw Error("Pending animation class is outside this project");
                for (int id = candidate.originalClasses_
                                  ? int(candidate.originalClasses_->entries().size())
                                  : count;
                     id < count; ++id)
                    if (!next.pending().contains(id))
                        next.entry(id);
                candidate.animationRoutes_ = std::move(next);
            } catch (const Error &e) {
                candidate.animationRoutes_.reset();
                candidate.retained_.remove("animationRoutes");
                if (candidate.originalItems_ && !candidate.addedItems_.isEmpty()) {
                    candidate.loadAnimationRoutes();
                    const int base = int(candidate.originalItems_->entries().size());
                    for (int i = 0; i < candidate.addedItems_.size(); ++i)
                        candidate.animationRoutes_->newEquipment(base + i);
                }
                candidate.importWarnings_
                    << QString("Skipped saved class-animation routes because they did not match "
                               "this ROM (%1). All other project edits were imported.")
                           .arg(QString::fromUtf8(e.what()));
            }
        } else {
            candidate.setAnimationRoutes(object["animationRoutes"].toObject());
        }
    } else if (!candidate.addedClasses_.isEmpty()) {
        candidate.loadAnimationRoutes();
        for (int added = 0; added < candidate.addedClasses_.size(); ++added) {
            const int id = int(candidate.originalClasses_->entries().size()) + added;
            const auto &record = candidate.addedClasses_[added].record;
            std::optional<AnimationRoutes::Entry> inherited;
            bool ambiguous = false;
            for (int source = 1; source < candidate.originalClasses_->entries().size(); ++source) {
                if (record != candidate.originalClasses_->entries()[source].record &&
                    record != candidate.record(Table::Classes, source).bytes)
                    continue;
                const auto entry = candidate.animationRoutes_->entry(source);
                if (inherited && *inherited != entry)
                    ambiguous = true;
                inherited = entry;
            }
            if (inherited && !ambiguous)
                candidate.animationRoutes_->setEntry(id, *inherited);
            else {
                candidate.animationRoutes_->requireAssignment(id);
                candidate.importWarnings_
                    << QString("Added class %1 has no saved animation template; choose its "
                               "animation source before export.")
                           .arg(id);
            }
        }
    }
    if (crossRomImport && object.contains("animationSequences")) {
        if (!object["animationSequences"].isObject())
            throw Error("Invalid saved private animation sequences");
        try {
            candidate.loadAnimationSequences();
            candidate.loadAnimationRoutes();
            auto next = *candidate.animationSequences_;
            next.apply(object["animationSequences"].toObject());
            next.validate(*candidate.animationRoutes_, candidate.records(Table::Classes).size());
            candidate.animationSequences_ = std::move(next);
            candidate.legacyAnimationSequencesImported_ = true;
        } catch (const Error &e) {
            candidate.animationSequences_ = AnimationSequences::load(candidate.rom_);
            candidate.legacyAnimationSequencesImported_ = false;
            candidate.retained_.remove("animationSequences");
            candidate.importWarnings_
                << QString("Skipped saved private animation sequences because they referenced "
                           "modified animation handles from a different source ROM (%1). All "
                           "other project edits were imported.")
                       .arg(QString::fromUtf8(e.what()));
        }
    } else if (candidate.animationSequences_) {
        candidate.loadAnimationRoutes();
        candidate.animationSequences_->validate(*candidate.animationRoutes_,
                                                candidate.records(Table::Classes).size());
    }
    if (object.contains("animationOverrides")) {
        if (!object["animationOverrides"].isObject()) throw Error("Invalid saved animation overrides");
        if (crossRomImport) {
            try {
                candidate.setAnimationOverrides(object["animationOverrides"].toObject());
            } catch (const Error &e) {
                candidate.animationOverrides_.reset();
                candidate.retained_.remove("animationOverrides");
                candidate.importWarnings_
                    << QString("Skipped saved animation overrides because they did not match this "
                               "ROM (%1). All other project edits were imported.")
                           .arg(QString::fromUtf8(e.what()));
            }
        } else {
            candidate.setAnimationOverrides(object["animationOverrides"].toObject());
        }
    } else candidate.importLegacyAnimationOverrides(candidate.legacy_);
    if (!object.contains("animationSequences")) candidate.importLegacyAnimationSequences(candidate.legacy_);
    candidate.validateAnimationAssignments();
    const auto spriteLibrary = object.contains("spriteLibrary")
                                   ? object["spriteLibrary"]
                                   : candidate.legacy_["patches"].toObject().value("spriteLibrary");
    if (!spriteLibrary.isUndefined() && !spriteLibrary.isNull()) {
        if (!spriteLibrary.isObject())
            throw Error("Invalid saved sprite library");
        candidate.sprites_ = SpriteLibrary::fromJson(spriteLibrary.toObject());
    }
    if (!object["records"].toObject().contains("consumables"))
        candidate.importLegacyConsumables(candidate.legacy_);
    if (object.contains("shops")) {
        if (!object["shops"].isObject())
            throw Error("Invalid saved shops");
        candidate.setShops(object["shops"].toObject());
    } else {
        candidate.importLegacyShops(candidate.legacy_);
    }
    if (object.contains("tools")) {
        if (!object["tools"].isObject())
            throw Error("Invalid saved tools");
        candidate.setTools(object["tools"].toObject());
    } else
        candidate.importLegacyTools(candidate.legacy_);
    if (object.contains("consumableEffects")) {
        if (!object["consumableEffects"].isObject())
            throw Error("Invalid saved consumable effects");
        candidate.setConsumableEffects(object["consumableEffects"].toObject());
    } else {
        candidate.importLegacyConsumableEffects(candidate.legacy_);
    }
    if (object.contains("encounters")) {
        if (!object["encounters"].isObject())
            throw Error("Invalid saved encounters");
        candidate.setEncounters(object["encounters"].toObject());
    } else {
        candidate.importLegacyEncounters(candidate.legacy_);
    }
    if (!object["encounters"].toObject().contains("globalRate"))
        candidate.importLegacyGlobalRate(candidate.legacy_);
    if (!object["encounters"].toObject().contains("rewards"))
        candidate.importLegacyRewards(candidate.legacy_);
    if (!object["encounters"].toObject().contains("scenarioRates"))
        candidate.importLegacyScenarioRates(candidate.legacy_);
    if (!object["encounters"].toObject().contains("customSquads"))
        candidate.importLegacyCustomSquads(candidate.legacy_);
    for (auto it = legacyClassTemplates.cbegin(); it != legacyClassTemplates.cend(); ++it) {
        const int target = it.key(), source = it.value();
        if (!object.contains("personalNames")) {
            auto personal = candidate.personalNames();
            personal.assign(target, personal.assignment(source));
            candidate.setPersonalNames(personal.json());
        }
        if (!object["tools"].toObject().contains("leaderAffinity")) {
            candidate.loadTools();
            candidate.tools_->copyClassAffinity(source, target);
        }
        if (!object["encounters"].toObject().contains("persuasion")) {
            candidate.loadEncounters();
            candidate.encounters_->copyClassPersuasion(source, target);
        }
    }
    if (object.contains("scenarios")) {
        if (!object["scenarios"].isObject())
            throw Error("Invalid saved scenarios");
        candidate.setScenarios(object["scenarios"].toObject());
    } else
        candidate.importLegacyScenarios(candidate.legacy_);
    if(object.contains("training")) candidate.setTraining(object["training"].toObject());
    if (object.contains("world")) {
        if (!object["world"].isObject())
            throw Error("Invalid saved scenario world data");
        candidate.setWorld(object["world"].toObject());
    } else
        candidate.importLegacyWorld(candidate.legacy_);
    if(object.contains("campaignMap")) {
        if(!object["campaignMap"].isObject()) throw Error("Invalid saved campaign map");
        candidate.setCampaignMap(object["campaignMap"].toObject());
    }
    if(object.contains("mapEdits")){
        if(!object["mapEdits"].isObject())throw Error("Invalid saved map edits");
        candidate.setMapEdits(object["mapEdits"].toObject());
    }
    if (object.contains("scenePrograms")) {
        if (!object["scenePrograms"].isObject())
            throw Error("Invalid saved scene programs");
        candidate.loadScenePrograms();
        candidate.scenePrograms_->apply(object["scenePrograms"].toObject());
    }
    if (object.contains("sceneEvents")) {
        if (!object["sceneEvents"].isObject())
            throw Error("Invalid saved scene event bindings");
        candidate.setSceneEvents(object["sceneEvents"].toObject());
    } else if (sceneEvents_ || object.contains("scenePrograms"))
        candidate.loadSceneEvents();
    if (candidate.sceneEvents_)
        candidate.sceneEvents_->validate(*candidate.scenePrograms_);
    if (object.contains("dialogues")) {
        if (!object["dialogues"].isObject())
            throw Error("Invalid saved dialogue edits");
        candidate.setDialogues(object["dialogues"].toObject());
    } else
        candidate.importLegacyDialogues(candidate.legacy_);
    if (object.contains("legacySceneImportVersion")) {
        if (object["legacySceneImportVersion"] != 1 || !object["scenePrograms"].isObject() ||
            !object["sceneEvents"].isObject() || !object["dialogues"].isObject())
            throw Error("Incomplete saved native conversion of browser scenes");
        candidate.legacyScenesImported_ = true;
    } else
        candidate.importLegacyScenes(candidate.legacy_);
    if (candidate.promotion_ && candidate.addedClasses_.isEmpty())
        candidate.promotion_ = Promotion::load(rom_);
    if (object.contains("promotion")) {
        if (!object["promotion"].isObject())
            throw Error("Invalid saved promotion data");
        candidate.setPromotion(object["promotion"].toObject());
    }
    if (object.contains("dayNightTransforms")) {
        if (!object["dayNightTransforms"].isObject())
            throw Error("Invalid saved day/night transform data");
        candidate.setDayNightTransforms(object["dayNightTransforms"].toObject());
    }
    if (!candidate.addedClasses_.isEmpty() &&
        (!object.contains("promotion") ||
         candidate.promotion_->classCount() != candidate.records(Table::Classes).size()))
        throw Error("Added classes require matching promotion data");
    for (const auto &bank : candidate.texts_)
        bank.validateRuntimeSize();
    candidate.setDeletedContent(object.contains("deletedContent")?object["deletedContent"].toObject():inheritedDeleted);
    if (candidate.rom().revision() == 0) {
        for (const auto &v : candidate.deletedContent_.value("classes").toArray()) {
            const int id = v.toInt();
            if (candidate.army_ && candidate.army_->routes().contains(id))
                candidate.army_->restoreRoute(id);
            if (candidate.animationSequences_) {
                for (int flags = 0; flags < 4; ++flags)
                    if (candidate.animationSequences_->find(id, flags))
                        candidate.removePrivateAnimation(id, flags);
            }
            if (candidate.animationOverrides_) {
                QJsonArray kept;
                for (const auto &entry : candidate.animationOverrides_->entries())
                    if (entry.toObject()["classId"].toInt() != id)
                        kept.append(entry);
                if (kept.size() != candidate.animationOverrides_->entries().size()) {
                    candidate.loadAnimationRoutes();
                    auto overrides = *candidate.animationOverrides_;
                    overrides.setEntries(kept, candidate.rom(), candidate.classData(),
                                         *candidate.animationRoutes_);
                    candidate.setAnimationOverrides(overrides.json());
                }
            }
        }
    }
    *this = std::move(candidate);
}
void Project::importLegacyGlobalRate(const QJsonObject &object) {
    // Copy the value; a reference into the temporary patch object would dangle.
    const QJsonValue value = object["patches"].toObject()["neutral_global_rate"];
    if (value.isUndefined() || value.isNull())
        return;
    if (!value.isObject())
        throw Error("Invalid imported global encounter rate");
    if (value.toObject().isEmpty())
        return;
    loadEncounters();
    encounters_->importLegacyGlobalRate(value.toObject());
}
void Project::importLegacyRewards(const QJsonObject &object) {
    const QJsonValue value = object["patches"].toObject()["creatureDrops"];
    if (value.isUndefined() || value.isNull())
        return;
    if (!value.isObject())
        throw Error("Invalid imported creature rewards");
    if (value.toObject().isEmpty())
        return;
    loadEncounters();
    encounters_->importLegacyRewards(value.toObject());
}
void Project::importLegacyScenarioRates(const QJsonObject &object) {
    const QJsonValue value =
        object["patches"].toObject()["neutral_encounters"].toObject()["scenario_rates"];
    if (value.isUndefined() || value.isNull())
        return;
    if (!value.isObject())
        throw Error("Invalid imported scenario rates");
    if (value.toObject().isEmpty())
        return;
    loadEncounters();
    encounters_->importLegacyScenarioRates(value.toObject());
}
void Project::importLegacyCustomSquads(const QJsonObject &object) {
    const QJsonValue value =
        object["patches"].toObject()["neutral_encounters"].toObject()["custom_squads"];
    if (value.isUndefined() || value.isNull())
        return;
    if (!value.isObject())
        throw Error("Invalid imported custom squads");
    if (value.toObject().isEmpty())
        return;
    loadEncounters();
    encounters_->importLegacyCustomSquads(value.toObject(), int(records(Table::Classes).size()));
}
void Project::importLegacyScenarios(const QJsonObject &object) {
    const auto patches = object["patches"].toObject();
    auto part = [&](const QString &key) {
        const auto value = patches[key];
        if (value.isUndefined() || value.isNull())
            return QJsonObject{};
        if (!value.isObject())
            throw Error("Invalid imported " + key);
        return value.toObject();
    };
    const auto scenario = part("scenario"), squads = part("squadOverrides"),
               oldSquads = part("squad_overrides");
    if (!squads.isEmpty() && !oldSquads.isEmpty() && squads != oldSquads)
        throw Error("Conflicting imported squad override sections");
    if (scenario.isEmpty() && squads.isEmpty() && oldSquads.isEmpty())
        return;
    loadScenarios();
    scenarios_->importBrowser(rom_, scenario, squads.isEmpty() ? oldSquads : squads, classData());
}
void Project::importLegacyScenes(const QJsonObject &object) {
    const auto value = object["patches"].toObject()["cutscenes"];
    if (value.isUndefined() || value.isNull())
        return;
    if (!value.isObject())
        throw Error("Invalid imported scene project");
    loadSceneEvents();
    auto imported = importBrowserScenes(rom_, *scenePrograms_, *sceneEvents_, value.toObject());
    scenePrograms_ = std::move(imported.programs);
    sceneEvents_ = std::move(imported.events);
    legacyScenesImported_ = true;
}
void Project::importLegacyDialogues(const QJsonObject &object) {
    const auto value = object["patches"].toObject()["cutscenes"];
    if (value.isUndefined() || value.isNull())
        return;
    if (!value.isObject())
        throw Error("Invalid imported cutscene project");
    loadDialogues();
    dialogues_->importBrowser(value.toObject());
}
void Project::importLegacyWorld(const QJsonObject &object) {
    const auto value = object["patches"].toObject()["scenario"];
    if (value.isUndefined() || value.isNull())
        return;
    if (!value.isObject())
        throw Error("Invalid imported scenario world data");
    loadWorld();
    world_->importBrowser(rom_, value.toObject());
}
void Project::importLegacyEncounters(const QJsonObject &object) {
    const auto patches = object["patches"].toObject();
    if (!patches.contains("neutral_encounters"))
        return;
    if (!patches["neutral_encounters"].isObject())
        throw Error("Invalid imported encounters");
    const auto values = patches["neutral_encounters"].toObject();
    if (values.isEmpty())
        return;
    loadEncounters();
    encounters_->importLegacy(values, int(records(Table::Classes).size()));
}
void Project::importLegacyConsumableEffects(const QJsonObject &object) {
    const auto patch = object["patches"].toObject();
    if (patch.contains("consumableEffects") && !patch["consumableEffects"].isObject())
        throw Error("Imported consumable effects must be an object");
    const auto values = patch["consumableEffects"].toObject();
    if (values.isEmpty())
        return;
    loadConsumableEffects();
    auto effects = *consumableEffects_;
    effects.importLegacy(values, object["version"].toInt());
    for (const auto &entry : ConsumableEffects::definitions()) {
        const auto def = entry.toObject();
        if (values.contains(def["projectKey"].toString()))
            editConsumableEffect(def["key"].toString(),
                                 effects.models()[def["key"].toString()].toObject());
    }
}
void Project::importLegacyConsumables(const QJsonObject &object) {
    const auto patch = object["patches"].toObject();
    if (patch.contains("consumables") && !patch["consumables"].isObject())
        throw Error("Imported consumables must be an object");
    const auto edits = patch["consumables"].toObject();
    auto number = [](const QJsonValue &v, int maximum) {
        const auto value = v.toDouble(-1);
        if (!v.isDouble() || !std::isfinite(value) || value != std::floor(value) || value < 0 ||
            value > maximum)
            throw Error("Invalid imported consumable value");
        return int(value);
    };
    for (auto it = edits.begin(); it != edits.end(); ++it) {
        bool ok = false;
        const auto id = it.key().toInt(&ok);
        if (!ok || QString::number(id) != it.key() || !it.value().isObject())
            throw Error("Invalid imported consumable ID");
        auto bytes = record(Table::Consumables, id).bytes;
        const auto fields = it.value().toObject();
        for (auto field = fields.begin(); field != fields.end(); ++field) {
            if (field.key() == "price" || field.key() == "flagHi")
                put16(bytes, field.key() == "price" ? 6 : 4, quint16(number(field.value(), 65535)));
            else if (field.key() == "flagLo") {
                if (!field.value().isArray() || field.value().toArray().size() > 4)
                    throw Error("Consumable metadata must contain at most four bytes");
                const auto values = field.value().toArray();
                for (int index = 0; index < values.size(); ++index)
                    put8(bytes, 8 + index, quint8(number(values[index], 255)));
            } else
                throw Error("Unrecognized imported consumable field: " + field.key());
        }
        replaceBytes(Table::Consumables, id, bytes);
    }
}
void Project::importLegacyShops(const QJsonObject &object) {
    const auto patch = object["patches"].toObject();
    if (patch.contains("shops") && !patch["shops"].isObject())
        throw Error("Imported shops must be an object");
    const auto importedShops = patch["shops"].toObject();
    if (!importedShops.isEmpty() ||
        object["rebuild_owners"].toObject()["shop_memberships"].toBool()) {
        loadShops();
        auto next = shops_->json();
        auto records = next["records"].toArray();
        for (auto it = importedShops.begin(); it != importedShops.end(); ++it) {
            bool ok = false;
            const auto id = it.key().toInt(&ok);
            if (!ok || QString::number(id) != it.key() || id < 0 || id >= Shops::count ||
                !it.value().isObject())
                throw Error("Invalid imported shop ID");
            const auto entry = it.value().toObject();
            if (entry.isEmpty())
                throw Error("Imported shop needs equipment or consumable membership");
            for (auto value = entry.begin(); value != entry.end(); ++value)
                if (value.key() != "items" && value.key() != "consumables")
                    throw Error("Unrecognized imported shop field: " + value.key());
            auto row = records[id].toObject();
            if (entry.contains("items"))
                row["equipment"] = entry["items"];
            if (entry.contains("consumables"))
                row["consumables"] = entry["consumables"];
            records[id] = row;
        }
        next["records"] = records;
        setShops(next);
    }
}
void Project::importLegacy(const QJsonObject &object) {
    if (object["format"] == "ob64-cutscene-project") {
        importLegacy(QJsonObject{{"format", "ob64-patch"},
                                 {"version", 36},
                                 {"patches", QJsonObject{{"cutscenes", object}}}});
        return;
    }
    if (object["format"] == "ob64-scenario-project") {
        importLegacy(QJsonObject{{"format", "ob64-patch"},
                                 {"version", 36},
                                 {"patches", QJsonObject{{"scenario", object}}}});
        return;
    }
    if (object.value("format").toString() != "ob64-patch")
        throw Error("Unsupported browser project format");
    int version = object.value("version").toInt();
    if (version < 9 || version > 36)
        throw Error("Browser project version requires an explicit migration before import");
    if (!object.value("patches").isObject())
        throw Error("Browser project patches must be an object");
    auto candidate = *this;
    auto patch = object.value("patches").toObject();
    for (auto table : {Table::Classes, Table::Items}) {
        auto key = table == Table::Classes ? QString("classDefs") : QString("items");
        if (patch.contains(key) && !patch[key].isObject())
            throw Error("Imported record table must be an object");
        auto rows = patch.value(key).toObject();
        for (auto it = rows.begin(); it != rows.end(); ++it) {
            bool ok = false;
            auto id = it.key().toInt(&ok);
            if (!ok || !it.value().isObject())
                throw Error("Invalid imported record ID");
            auto bytes = candidate.record(table, id).bytes;
            auto entry = it.value().toObject();
            if (table == Table::Items) {
                for (auto value = entry.begin(); value != entry.end(); ++value) {
                    int field = -1;
                    for (int n = 0; n < fields(table).size(); ++n)
                        if (fields(table)[n].key == value.key())
                            field = n;
                    if (field < 0)
                        throw Error("Unrecognized imported item field: " + value.key());
                    double number =
                        value.value().toDouble(std::numeric_limits<double>::quiet_NaN());
                    if (!std::isfinite(number) || std::floor(number) != number ||
                        number < fields(table)[field].minimum() ||
                        number > fields(table)[field].maximum())
                        throw Error("Invalid imported item field value");
                    candidate.setValue(table, id, field, int(number));
                }
                continue;
            }
            if (table == Table::Classes && entry.contains("record_index") &&
                entry["record_index"].toInt() != id + 1)
                throw Error("Imported class record index disagrees with class ID");
            if (entry.contains("bytes") && !entry["bytes"].isObject())
                throw Error("Imported class bytes must be an object");
            auto changes = entry.value("bytes").toObject();
            for (auto v = changes.begin(); v != changes.end(); ++v) {
                int offset = v.key().toInt(&ok);
                double value = v.value().toDouble(-1);
                if (!ok || offset < 0 || offset >= bytes.size() || value < 0 || value > 255 ||
                    std::floor(value) != value)
                    throw Error("Invalid imported record byte");
                int header = table == Table::Classes ? 12 : 4, body = int(bytes.size()) - header;
                put8(bytes, offset < body ? offset + header : offset - body, quint8(value));
            }
            candidate.replaceBytes(table, id, bytes);
        }
    }
    if (patch.contains("item_prices") && !patch["item_prices"].isObject())
        throw Error("Imported item prices must be an object");
    const auto prices = patch.value("item_prices").toObject();
    for (auto it = prices.begin(); it != prices.end(); ++it) {
        bool ok = false;
        int id = it.key().toInt(&ok);
        double value = it.value().toDouble(-1);
        if (!ok || value < 0 || value > 65535 || std::floor(value) != value)
            throw Error("Invalid imported item price");
        auto bytes = candidate.record(Table::Items, id).bytes;
        put16(bytes, 8, quint16(value));
        candidate.replaceBytes(Table::Items, id, bytes);
    }
    candidate.importLegacyShops(object);
    candidate.importLegacyConsumables(object);
    candidate.importLegacyConsumableEffects(object);
    candidate.importLegacyTools(object);
    candidate.importLegacyIconArtwork(object);
    candidate.importLegacyAvatarArtwork(object);
    candidate.importLegacyArmyArtwork(object);
    candidate.importLegacyCombatArtwork(object);
    candidate.importLegacyAnimationOverrides(object);
    candidate.importLegacyAnimationSequences(object);
    if (patch.contains("spriteLibrary") && !patch["spriteLibrary"].isNull()) {
        if (!patch["spriteLibrary"].isObject()) throw Error("Invalid imported sprite library");
        candidate.sprites_.merge(SpriteLibrary::fromJson(patch["spriteLibrary"].toObject()));
    }
    candidate.importLegacyEncounters(object);
    candidate.importLegacyGlobalRate(object);
    candidate.importLegacyRewards(object);
    candidate.importLegacyScenarioRates(object);
    candidate.importLegacyCustomSquads(object);
    candidate.importLegacyScenarios(object);
    candidate.importLegacyWorld(object);
    candidate.importLegacyDialogues(object);
    candidate.importLegacyScenes(object);
    candidate.legacy_ = object;
    if (patch.contains("descriptions") && !patch["descriptions"].isObject())
        throw Error("Imported descriptions must be an object");
    const auto descriptions = patch.value("descriptions").toObject();
    for (auto bank = descriptions.begin(); bank != descriptions.end(); ++bank) {
        if (!bank.value().isObject())
            throw Error("Imported description bank must be an object");
        const auto rows = bank.value().toObject();
        for (auto row = rows.begin(); row != rows.end(); ++row) {
            bool ok = false;
            int id = row.key().toInt(&ok);
            if (!ok || !row.value().isString())
                throw Error("Invalid imported description");
            candidate.setText(bank.key(), id, row.value().toString());
        }
    }
    candidate.importWarnings_.clear();
    if (patch.contains("statGates")) {
        if (!patch["statGates"].isObject())
            throw Error("Invalid imported stat gates");
        const auto gates = patch["statGates"].toObject();
        if (!gates.isEmpty()) {
            candidate.loadPromotion();
            const QStringList keys = {"str", "vit", "int", "men", "agi", "dex", "alnMin", "alnMax"};
            for (auto row = gates.begin(); row != gates.end(); ++row) {
                bool ok = false;
                auto id = row.key().toInt(&ok);
                if (!ok || !row.value().isObject())
                    throw Error("Invalid imported stat gate row");
                const auto values = row.value().toObject();
                for (auto field = values.begin(); field != values.end(); ++field) {
                    auto v = field.value().toDouble(-1);
                    if (!std::isfinite(v) || v != std::floor(v) || v < 0 || v > 255)
                        throw Error("Invalid imported stat gate value");
                    candidate.promotion_->setGate(id, keys.indexOf(field.key()), int(v));
                }
            }
        }
    }
    if (patch.contains("classFamilies") && !patch["classFamilies"].isNull()) {
        if (!patch["classFamilies"].isObject())
            throw Error("Invalid imported class families");
        candidate.loadPromotion();
        candidate.promotion_->families =
            Promotion::validateFamilies(patch["classFamilies"].toObject());
    }
    auto pending = candidate.pendingLegacySections();
    if (!pending.isEmpty())
        candidate.importWarnings_ = {
            "Retained sections awaiting native support: " + pending.join(", ") +
            ". Export will preserve your work by stopping until these sections can be built."};
    *this = std::move(candidate);
}
QStringList Project::pendingLegacySections() const {
    std::function<bool(QJsonValue)> changed = [&](QJsonValue value) {
        if (value.isNull() || value.isUndefined())
            return false;
        if (value.isArray())
            return !value.toArray().isEmpty();
        if (value.isObject()) {
            const auto object = value.toObject();
            for (auto it = object.begin(); it != object.end(); ++it) {
                if (it.key() == "schemaVersion" || it.key() == "schema")
                    continue;
                if (changed(it.value()))
                    return true;
            }
            return false;
        }
        return true;
    };
    QStringList pending;
    const auto patches = legacy_.value("patches").toObject();
    for (auto it = patches.begin(); it != patches.end(); ++it) {
        if (it.key() == "spriteLibrary")
            continue;
        if(it.key()=="combatAnimationOverrides"&&animationOverrides_)
            continue;
        if(it.key()=="art" && (icons_ || avatars_ || army_ || combat_ || legacyAnimationSequencesImported_)) {
            const auto sections=it.value().toObject();
            for(auto section=sections.begin();section!=sections.end();++section)
                if(section.key()!="schemaVersion" && !(section.key()=="icons" && icons_) && !(section.key()=="avatars" && avatars_) && !(section.key()=="armySprites" && army_) && !(section.key()=="animations" && combat_) && !(section.key()=="separations" && legacyAnimationSequencesImported_) && changed(section.value()))
                    pending << "art."+section.key();
            continue;
        }
        if (it.key() == "tools" && tools_) {
            const auto values = it.value().toObject();
            for (auto setting = values.begin(); setting != values.end(); ++setting)
                if (setting.key() != "experience-size-scale" &&
                    setting.key() != "cf-army-counter" && setting.key() != "character-card-luck" &&
                    setting.key() != "squad-menu-alignment" &&
                    setting.key() != "high-attack-streamsplit" && changed(setting.value()))
                    pending << "tools." + setting.key();
            continue;
        }
        if (it.key() == "cutscenes" && legacyScenesImported_)
            continue;
        if (scenarios_ && (it.key() == "squadOverrides" || it.key() == "squad_overrides"))
            continue;
        if (scenarios_ && it.key() == "scenario") {
            const QSet<QString> consumed{
                "format",        "version",        "created_at",  "source",           "settings",
                "modifiedEsets", "levelBaseEdits", "addedSquads", "squadLevelCopies", "layers"};
            const auto parts = it.value().toObject();
            for (auto part = parts.begin(); part != parts.end(); ++part)
                if (!consumed.contains(part.key()) &&
                    !(world_ &&
                      (part.key() == "modifiedTreasures" || part.key() == "siteAllegiances" ||
                       part.key() == "strongholdFields")) &&
                    changed(part.value()))
                    pending << "scenario." + part.key();
            continue;
        }
        if (it.key() == "neutral_global_rate" && encounters_)
            continue;
        if (it.key() == "creatureDrops" && encounters_)
            continue;
        if (it.key() == "neutral_encounters" && encounters_) {
            const auto parts = it.value().toObject();
            for (auto part = parts.begin(); part != parts.end(); ++part)
                if (part.key() != "scenario_slices" && part.key() != "terrain_rates" &&
                    part.key() != "scenario_rates" && part.key() != "custom_squads" &&
                    changed(part.value()))
                    pending << "neutral_encounters." + part.key();
            continue;
        }
        if (it.key() != "classDefs" && it.key() != "items" && it.key() != "item_prices" &&
            it.key() != "descriptions" && it.key() != "statGates" && it.key() != "classFamilies" &&
            it.key() != "shops" && it.key() != "consumables" && it.key() != "consumableEffects" &&
            changed(it.value()))
            pending << it.key();
    }
    const auto owners = legacy_.value("rebuild_owners").toObject();
    for (auto it = owners.begin(); it != owners.end(); ++it) {
        if (it.key() == "schema")
            continue;
        if (it.key() == "shop_memberships" && it.value().isBool() && shops_)
            continue;
        if (it.key() == "experience_scale_percent" && (tools_ || it.value().toInt() == 100))
            continue;
        if (it.key() == "chaos_frame_counter" && tools_)
            continue;
        if ((it.key() == "character_card_luck" || it.key() == "squad_menu_alignment" ||
             it.key() == "high_attack_streamsplit") && tools_)
            continue;
        if (it.value().isBool() && !it.value().toBool())
            continue;
        pending << "rebuild owner " + it.key();
    }
    return pending;
}
void atomicWrite(const QString &path, const QByteArray &data) {
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit())
        throw Error("Cannot save " + path + ": " + file.errorString());
}
void Project::saveFolder(const QString &folder) const {
    if (!QDir().mkpath(folder))
        throw Error("Cannot create project folder");
    saveJsonFile(QDir(folder).filePath("project.json"));
}
void Project::saveJsonFile(const QString &path) const {
    const QFileInfo file(path);
    if (!rom_.sourcePath().isEmpty() && file.exists() && file == QFileInfo(rom_.sourcePath()))
        throw Error("A project file cannot overwrite the source ROM");
    auto object = manifest();
    object.remove("sourcePath");
    const auto bytes = QJsonDocument(object).toJson();
    if (bytes.size() > 512 * 1024 * 1024)
        throw Error("Project exceeds the 512 MiB document limit");
    atomicWrite(path, bytes);
}
QJsonObject Project::readProject(const QString &path) {
    constexpr qsizetype limit = 512 * 1024 * 1024;
    QFile file(QFileInfo(path).isDir() ? QDir(path).filePath("project.json") : path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > limit)
        throw Error("Cannot read project or project is too large");
    return decodeProject(file.readAll());
}
QJsonObject decodeProject(QByteArray bytes) {
    constexpr qsizetype limit = 512 * 1024 * 1024;
    if(bytes.size()>limit)throw Error("Project exceeds the document limit");
    if (isZipArchiveBytes(bytes))
        return unpackProjectArchive(bytes, limit);
    if (bytes.startsWith("LC05PACK\n")) {
        bytes = bytes.mid(9);
        if (bytes.size() < 5 || u32(bytes, 0) == 0 || u32(bytes, 0) > limit)
            throw Error("Project archive exceeds decoded size limit");
        uLongf produced = u32(bytes, 0);
        uLong consumed = uLong(bytes.size() - 4);
        QByteArray decoded(qsizetype(produced), Qt::Uninitialized);
        const int status = uncompress2(reinterpret_cast<Bytef *>(decoded.data()), &produced,
            reinterpret_cast<const Bytef *>(bytes.constData() + 4), &consumed);
        if (status != Z_OK || produced != uLongf(decoded.size()) || consumed != uLong(bytes.size() - 4))
            throw Error("Damaged project archive");
        bytes = std::move(decoded);
    }
    QJsonParseError error;
    auto doc = QJsonDocument::fromJson(bytes, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject())
        throw Error("Invalid project JSON: " + error.errorString());
    return doc.object();
}
void Project::saveArchive(const QString &path) const {
    if (!rom_.sourcePath().isEmpty() &&
        QFileInfo(path).canonicalFilePath() == QFileInfo(rom_.sourcePath()).canonicalFilePath())
        throw Error("A project archive cannot overwrite the source ROM");
    atomicWrite(path, packProjectArchive(manifest()));
}
QByteArray Project::rebuildRecords() const {
    auto out = rom().bytes();
    for (const auto &[table, records] : tables_)
        for (const auto &r : records) {
            if (r.romOffset < 0 || r.romOffset + r.bytes.size() > out.size())
                throw Error("Record allocation exceeds ROM");
            out.replace(r.romOffset, r.bytes.size(), r.bytes);
        }
    return out;
}
} // namespace lordly
