#include "engine/project.h"
#include "engine/project_internal.h"
#include <QStringList>

namespace lordly::project_detail {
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
} // namespace lordly::project_detail

namespace lordly {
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
} // namespace lordly
