#include "engine/save_document_internal.h"
#include "engine/class_data.h"
#include "engine/project.h"
#include <QPair>
#include <QSet>
#include <algorithm>
#include <cmath>

namespace lordly {
int SaveDocument::address(SaveTable table, int row) const {
    if (table == SaveTable::Characters && row >= 1 && row < 100 &&
        u8(ram_, save_detail::roster + row * save_detail::stride + 17))
        return save_detail::roster + row * save_detail::stride;
    if (table == SaveTable::Equipment && row >= 0 && row < equipCapacity()) {
        if (!battery())
            return equipBase_ + row * 4;
        return row < 278 ? 0x196b00 + row * 4 : save_detail::extraEquipOffset + (row - 278) * 4;
    }
    if (table == SaveTable::Consumables && row >= 0 && row < bagCapacity()) {
        if (!battery())
            return bagBase_ + row * 4;
        return row < 40 ? 0x193ac0 + row * 4 : save_detail::extraBagOffset + (row - 40) * 4;
    }
    if (table == SaveTable::Game && row == 0)
        return 0;
    throw Error("Invalid save record selection");
}
QVector<int> SaveDocument::rows(SaveTable table) const {
    QVector<int> result;
    if (table == SaveTable::Characters) {
        for (int i = 1; i < 100; ++i)
            if (u8(ram_, save_detail::roster + i * save_detail::stride + 17))
                result.append(i);
    } else if (table == SaveTable::Game)
        result.append(0);
    else {
        const int count = table == SaveTable::Consumables ? bagCapacity() : equipCapacity();
        for (int i = 0; i < count; ++i) {
            result.append(i);
            if (!u32(ram_, address(table, i)))
                break; // Include the next free inventory row.
        }
    }
    return result;
}
QVector<SaveField> SaveDocument::fields(SaveTable table) const {
    if (table == SaveTable::Game) {
        const unsigned month = u8(ram_, 0x196a32), year = u16(ram_, 0x196a30);
        const auto days = month >= 1 && month <= 15 ? daysInMonth(year, month) : 31;
        const unsigned bMonth = u8(ram_, 0x196a74), bYear = u16(ram_, 0x196a72);
        const auto bDays = bMonth >= 1 && bMonth <= 15 ? daysInMonth(bYear, bMonth) : 30;
        const unsigned cMonth = u8(ram_, 0x19367a), cYear = u16(ram_, 0x193678);
        const auto cDays = cMonth >= 1 && cMonth <= 15 ? daysInMonth(cYear, cMonth) : 30;
        return {{"armyName", "Army name", 0x196a58, 18, 0, 0},
                {"goth", "Goth", 0x196a6c, 4, 0, 0x7fffffff},
                {"chaosFrame", "Chaos Frame", 0x1936a9, 1, 0, 100},
                {"playHours", "Play hours", 0x196a28, 2, 0, 9999},
                {"playMinutes", "Play minutes", 0x196a2a, 1, 0, 59},
                {"playSeconds", "Play seconds", 0x196a2b, 1, 0, 59},
                {"stageHour", "Stage hour", 0x196a2c, 2, 0, 23},
                {"stageMinute", "Stage minute", 0x196a2e, 1, 0, 59},
                {"birthYear", "Protagonist birth year", 0x196a72, 2, 0, 998},
                {"birthMonth", "Protagonist birth month", 0x196a74, 1, 0, 15},
                {"birthDay", "Protagonist birth day", 0x196a75, 1, 0, quint32(bDays)},
                {"battleDeaths", "Battle deaths", 0x196a70, 2, 0, 16383},
                {"chronicleYear", "Chronicle year", 0x193678, 2, 0, 998},
                {"chronicleMonth", "Chronicle month", 0x19367a, 1, 0, 15},
                {"chronicleDay", "Chronicle day", 0x19367b, 1, 0, quint32(cDays)},
                {"locationId", "Location ID", 0x1936aa, 1, 0, 63},
                {"scenarioId", "Scenario ID", 0x1936a7, 1, 0, 255},
                {"sceneCounter", "Scene counter", 0x1936ab, 1, 0, 127},
                {"stageBaseLevel", "Stage base level", 0x1936ac, 1, 0, 99},
                {"openingQuizOrder", "Opening quiz order", 0x1936a6, 1, 0, 255},
                {"year", "Year", 0x196a30, 2, 0, 998},
                {"month", "Month", 0x196a32, 1, 1, 15},
                {"day", "Day", 0x196a33, 1, 1, quint32(days)}};
    }
    if (table == SaveTable::Consumables)
        return {{"id", "Consumable / treasure ID", 0, 2, 0, quint32(maxConsumableId())},
                {"count", "Owned", 3, 1, 0, battery() ? 127U : 255U}};
    if (table == SaveTable::Equipment)
        return {{"id", "Equipment ID", 0, 2, 0, 510},
                {"owned", "Owned", 3, 1, 0, battery() ? 127U : 255U}};
    return {{"name", "Name", 0, battery() ? 13 : 17, 0, 0},
            {"class", "Primary class", 17, 1, 1, quint32(classCount_ - 1)},
            {"secondaryClass", "Current class", 18, 1, 0, quint32(classCount_ - 1)},
            {"level", "Level", 19, 1, 1, 99},
            {"gender", "Gender / voice", 20, 1, 0, 7},
            {"hpMax", "Maximum HP", 22, 2, 1, 999},
            {"hpCur", "Current HP", 24, 2, 0, 999},
            {"element", "Element", 26, 1, 0, 4},
            {"alignment", "Alignment", 27, 1, 0, 100},
            {"strength", "Strength", 28, 2, 0, 999},
            {"vitality", "Vitality", 30, 2, 0, 999},
            {"intelligence", "Intelligence", 32, 2, 0, 999},
            {"mentality", "Mentality", 34, 2, 0, 999},
            {"agility", "Agility", 36, 2, 0, 999},
            {"dexterity", "Dexterity", 38, 2, 0, 999},
            {"luck", "Luck", 40, 1, 0, 100},
            {"weapon", "Weapon", 42, 2, 0, 510},
            {"body", "Body armor", 44, 2, 0, 510},
            {"offhand", "Off-hand", 46, 2, 0, 510},
            {"head", "Head slot", 48, 2, 0, 510},
            {"fatigue", "Fatigue", 50, 1, 0, 100},
            {"petrified", "Petrified", 51, 1, 0, 1},
            {"squadLeader", "Squad leader", 51, 1, 0, 1},
            {"experience", "Experience", 53, 1, 0, 99}};
}
QVariant SaveDocument::value(SaveTable table, int row, const QString &key) const {
    const int base = address(table, row);
    for (const auto &field : fields(table))
        if (field.key == key) {
            if (key == "name")
                return QVariant(save_detail::decodeSaveName(ram_, base, battery()));
            if (key == "armyName")
                return QVariant(save_detail::decodeSaveName(ram_, base + field.offset, false));
            if (table == SaveTable::Characters && key == "petrified")
                return QVariant((u8(ram_, base + 51) & 4U) ? 1U : 0U);
            if (table == SaveTable::Characters && key == "squadLeader")
                return QVariant((u8(ram_, base + 51) & 2U) ? 1U : 0U);
            return QVariant(save_detail::number(ram_, base + field.offset, field.bytes));
        }
    throw Error("Unknown save field");
}
SaveChange SaveDocument::planEdit(SaveTable table, int row, const QString &key,
                                  const QVariant &value) const {
    SaveChange result;
    result.slot = slot_;
    const auto list = fields(table);
    const auto it =
        std::find_if(list.begin(), list.end(), [&](const auto &f) { return f.key == key; });
    if (it == list.end())
        throw Error("Unknown save field");
    if (value == this->value(table, row, key))
        return result;
    const auto &field = *it;
    const int base = address(table, row), at = base + field.offset;
    if (table == SaveTable::Equipment || table == SaveTable::Consumables) {
        const auto currentId = u16(ram_, base);
        if (key == "id" && currentId)
            throw Error(
                "Existing inventory IDs are preserved; edit the quantity or use the empty row");
        if (key != "id" && !currentId && value.toUInt())
            throw Error("Select an item before setting its quantity");
        if (key == "id" && value.toUInt())
            for (int existing : rows(table))
                if (existing != row && u16(ram_, address(table, existing)) == value.toUInt())
                    throw Error("This item already has an inventory entry");
    }
    if (table == SaveTable::Characters && key == "squadLeader")
        throw Error("Squad leader status is managed through Army Management");
    QByteArray replacement(field.bytes, 0);
    if (key == "name" || key == "armyName") {
        const auto text = value.toString();
        const bool packedName = key == "name" && battery();
        if ((key == "name" && text.isEmpty()) || text.size() >= field.bytes)
            throw Error(QString("%1 needs %2..%3 printable ASCII characters")
                            .arg(field.label)
                            .arg(key == "name" ? 1 : 0)
                            .arg(field.bytes - 1));
        for (int i = 0; i < text.size(); ++i) {
            const auto ch = text[i].unicode();
            if (ch < 32 || ch > 126)
                throw Error("Name contains an unsupported character");
            replacement[i] = char(ch + (packedName ? 16 : 0));
        }
        if (packedName)
            replacement[text.size()] = char(-1);
    } else if (table == SaveTable::Characters && key == "petrified") {
        bool ok = false;
        const double number = value.toDouble(&ok);
        if (!ok || (number != 0.0 && number != 1.0))
            throw Error("Petrified must be 0 or 1");
        const quint8 oldByte = u8(ram_, base + 51);
        put8(replacement, 0, number != 0.0 ? quint8(oldByte | 4U) : quint8(oldByte & ~4U));
    } else {
        bool ok = false;
        const double number = value.toDouble(&ok);
        if (!ok || !std::isfinite(number) || number != std::floor(number) ||
            number < field.minimum || number > field.maximum)
            throw Error(
                QString("%1 must be %2..%3").arg(field.label).arg(field.minimum).arg(field.maximum));
        if (table == SaveTable::Characters && ((key == "hpCur" && number > u16(ram_, base + 22)) ||
                                               (key == "hpMax" && number < u16(ram_, base + 24))))
            throw Error("Current HP cannot exceed maximum HP");
        save_detail::writeNumber(replacement, 0, field.bytes, quint32(number));
    }
    if (table == SaveTable::Game && (key == "year" || key == "month" || key == "day")) {
        auto date = ram_.mid(0x196a30, 4);
        date.replace(at - 0x196a30, field.bytes, replacement);
        if (u8(date, 3) < 1 || u8(date, 3) > daysInMonth(u16(date, 0), u8(date, 2)))
            throw Error(
                "That date has no such day; choose a valid day before changing month or year");
    }
    if (table == SaveTable::Game && (key == "birthYear" || key == "birthMonth" || key == "birthDay")) {
        auto date = ram_.mid(0x196a72, 4);
        date.replace(at - 0x196a72, field.bytes, replacement);
        if (u8(date, 2) >= 1 && u8(date, 2) <= 15 && u8(date, 3) > daysInMonth(u16(date, 0), u8(date, 2)))
            throw Error("Birth day exceeds the length of that month");
    }
    if (table == SaveTable::Game && (key == "chronicleYear" || key == "chronicleMonth" || key == "chronicleDay")) {
        auto date = ram_.mid(0x193678, 4);
        date.replace(at - 0x193678, field.bytes, replacement);
        if (u8(date, 2) >= 1 && u8(date, 2) <= 15 && u8(date, 3) > daysInMonth(u16(date, 0), u8(date, 2)))
            throw Error("Chronicle day exceeds the length of that month");
    }
    if (table == SaveTable::Consumables && key == "count") {
        const int assigned = battery() ? consumableAssigned(u16(ram_, base)) : u8(ram_, base + 2);
        if (u8(replacement, 0) < assigned)
            throw Error(
                QString("This item has %1 copies assigned to squads; owned count cannot be lower")
                    .arg(assigned));
    }
    return planBytes(at, replacement);
}
SaveChange SaveDocument::planCharacterClassEdit(int row, const QString &key, const QVariant &value,
                                                const ClassData &classes) const {
    if (key != "class" && key != "secondaryClass")
        throw Error("Choose a primary or current character class");
    const auto scalar = planEdit(SaveTable::Characters, row, key, value);
    if (!canEditUnits() || scalar.spans.isEmpty())
        return scalar;
    auto candidate = *this;
    candidate.apply(scalar, true);
    QVector<SaveUnit> affected;
    int references = 0;
    for (const auto &unit : candidate.units()) {
        if (!unit.members.contains(row))
            continue;
        references += int(std::count(unit.members.begin(), unit.members.end(), row));
        if (unit.members[0] == row) {
            const auto pair = candidate.memberClasses(row);
            if (!classes.commandType(pair.first, pair.second))
                throw Error(
                    "This class cannot lead the character's squad; change the squad leader first");
        }
        affected << unit;
    }
    if (references > 1)
        throw Error("This character has conflicting squad membership");
    if (!affected.isEmpty())
        candidate.apply(candidate.planMembershipChange(affected, classes, false), true);
    return difference(candidate.data_, slotOffset(slot_), slotSize(slot_));
}
void SaveDocument::setClassCount(int count) {
    if (count < 165 || count > 256)
        throw Error("Invalid save class catalog");
    classCount_ = count;
}
void SaveDocument::validateClassEdits(int count) const {
    if (count < 165 || count > 256)
        throw Error("Invalid save class catalog");
    auto original = *this;
    original.data_ = originalData_;
    const auto check = [&](const QByteArray &before, const QByteArray &after) {
        for (int id = 1; id < 100; ++id)
            for (int offset : {17, 18}) {
                const int at = save_detail::roster + save_detail::stride * id + offset;
                if (u8(before, at) != u8(after, at) && u8(after, at) >= count)
                    throw Error(QString("Edited character %1 references class %2, which is absent "
                                        "from this ROM project")
                                    .arg(id)
                                    .arg(u8(after, at)));
            }
    };
    if (battery()) {
        for (int slot : allSlotIds())
            if (validSlot(slot))
                check(original.decode(slot), decode(slot));
    } else
        check(originalData_, data_);
}
void SaveDocument::validateEquipmentEdits(int count) const {
    if (count < 278 || count > 511)
        throw Error("Invalid save item catalog");
    auto original = *this, current = *this;
    original.data_ = originalData_;
    auto check = [&](const QByteArray &before, const QByteArray &after) {
        auto field = [&](int at) {
            if (u16(before, at) != u16(after, at) && u16(after, at) >= count)
                throw Error("Edited save references equipment absent from this ROM project");
        };
        for (int id = 1; id < 100; ++id)
            for (int at : {42, 44, 46, 48})
                field(save_detail::roster + save_detail::stride * id + at);
        const int eqCap = current.equipCapacity();
        for (int id = 0; id < eqCap; ++id)
            field(current.address(SaveTable::Equipment, id));
    };
    if (battery()) {
        for (int slot : allSlotIds())
            if (validSlot(slot)) {
                current.selectSlot(slot);
                check(original.decode(slot), decode(slot));
            }
    } else
        check(originalData_, data_);
}
void SaveDocument::validateUnitSupplyEdits(const Project &project) const {
    if (!battery())
        return;
    auto original = *this, current = *this;
    original.data_ = originalData_;
    const auto allowed = carryableItems(project);
    const auto classes = project.classData();
    for (int slot : normalSlotIds()) {
        if (!validSlot(slot))
            continue;
        const auto before = original.decode(slot);
        current.selectSlot(slot);
        original.selectSlot(slot);
        QSet<int> changedOwnership;
        const int cap = current.bagCapacity();
        for (int row = 0; row < cap; ++row) {
            const int at = current.address(SaveTable::Consumables, row);
            const int id = u16(current.ram_, at);
            if (id && before.mid(at, 4) != current.ram_.mid(at, 4))
                changedOwnership << id;
        }
        for (int id = 1; id < 256; ++id) {
            const int assigned = current.consumableAssigned(id);
            if ((changedOwnership.contains(id) || assigned > original.consumableAssigned(id)) &&
                assigned > current.consumableOwned(id))
                throw Error(QString("Item %1 in slot %2 has more assigned copies than owned")
                                .arg(id)
                                .arg(slot + 1));
        }
        for (const auto &unit : current.units()) {
            const int at = sourceBase_ + unit.index * 25 + 13;
            if (before.mid(at, 10) == current.ram_.mid(at, 10))
                continue; // Opening/exporting does not normalize an unusual original save.
            int count = 0;
            for (int i = 0; i < 10; ++i) {
                const int id = unit.supplies[i];
                count += id != 0;
                if (id != u8(before, at + i) && id != 0 && !allowed.contains(id))
                    throw Error(QString("Edited carried item %1 in slot %2, squad %3 is no longer "
                                        "supported by this ROM project")
                                    .arg(id)
                                    .arg(slot + 1)
                                    .arg(unit.index + 1));
            }
            if (count > current.unitCarryingCapacity(unit.index, classes))
                throw Error(QString("Edited carried items in slot %1, squad %2 exceed the current "
                                    "class carrying capacity")
                                .arg(slot + 1)
                                .arg(unit.index + 1));
        }
    }
}
SaveChange SaveDocument::planArmyRefresh(const Project &project) const {
    if (!battery() || project.rom().revision() != 0)
        return difference(data_, 0, int(data_.size()));
    const auto classes = project.classData(), priorClasses = ClassData::load(project.rom());
    auto candidate = *this, original = *this;
    candidate.setMovementRules(project);
    original.data_ = originalData_;
    const auto available = [](const ClassData &rules, QPair<int, int> pair) {
        return pair.first >= 0 && pair.second >= 0 && pair.first < rules.entries().size() &&
               pair.second < rules.entries().size();
    };
    const auto rulesChanged = [&](QPair<int, int> pair, bool commandOnly = false) {
        const bool before = available(priorClasses, pair), after = available(classes, pair);
        if (!before || !after)
            return before != after; // Preserve an unchanged reference absent from both catalogs.
        return priorClasses.commandType(pair.first, pair.second) !=
                   classes.commandType(pair.first, pair.second) ||
               (!commandOnly && (priorClasses.unitSize(pair.first, pair.second) !=
                                     classes.unitSize(pair.first, pair.second) ||
                                 priorClasses.carryingCapacity(pair.first, pair.second) !=
                                     classes.carryingCapacity(pair.first, pair.second) ||
                                 priorClasses.movementType(pair.first, pair.second) !=
                                     classes.movementType(pair.first, pair.second)));
    };
    for (int slot : normalSlotIds()) {
        if (!candidate.validSlot(slot))
            continue;
        candidate.selectSlot(slot);
        const auto before = original.decode(slot);
        QVector<SaveUnit> affected;
        try {
            for (const auto &unit : candidate.units()) {
                const int at = sourceBase_ + unit.index * 25;
                const bool added = (u8(before, at + 1) & 0x81) != 1;
                bool changed = added || before.mid(at + 2, 10) != candidate.ram_.mid(at + 2, 10);
                bool leaderChanged = added || u8(before, at + 2) != unit.members[0];
                for (int member : unit.members) {
                    if (!member || member >= 220)
                        continue;
                    const int character = member < 100 ? member : 0,
                              base = save_detail::roster + character * save_detail::stride;
                    const bool pairChanged =
                        before.mid(base + 17, 2) != candidate.ram_.mid(base + 17, 2);
                    const QPair<int, int> pair{u8(candidate.ram_, base + 17),
                                               u8(candidate.ram_, base + 18)};
                    changed |= pairChanged || (pair.first && rulesChanged(pair)) ||
                               (member >= 100 && rulesChanged({1, 1}));
                    if (member == unit.members[0])
                        leaderChanged |= pairChanged || (pair.first && rulesChanged(pair, true));
                }
                if (!changed)
                    continue;
                if (leaderChanged) {
                    const auto pair = candidate.memberClasses(unit.members[0]);
                    if (!classes.commandType(pair.first, pair.second))
                        throw Error(
                            QString("Squad %1 now has a leader whose class cannot command it")
                                .arg(unit.label));
                }
                affected << unit;
            }
            if (!affected.isEmpty())
                candidate.apply(candidate.planMembershipChange(affected, classes, false), true);
        } catch (const Error &error) {
            throw Error(
                QString("Save slot %1: %2").arg(slot + 1).arg(QString::fromUtf8(error.what())));
        }
    }
    return difference(candidate.data_, 0, int(data_.size()));
}
} // namespace lordly
