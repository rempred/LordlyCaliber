#include "engine/save_document_internal.h"
#include "engine/class_data.h"
#include "engine/item_data.h"
#include "engine/name_tables.h"
#include "engine/project.h"
#include "game/army/character.h"
#include "game/army/leader.h"
#include "game/army/soldier_reserve.h"
#include <QSet>
#include <QStringList>
#include <algorithm>
#include <array>

namespace lordly {
QVector<SaveUnit> SaveDocument::units() const {
    QVector<SaveUnit> result;
    for (int i = 0; i < 30; ++i) {
        const int at = sourceBase_ + i * 25;
        // Army materialization at z64 C1820..C1830 selects these persistent rows.
        if ((u8(ram_, at + 1) & 0x81) != 1)
            continue;
        SaveUnit unit;
        unit.index = i;
        unit.label = u8(ram_, at);
        unit.unity = u8(ram_, at + 12);
        unit.tactic = u8(ram_, at + 23);
        for (int member = 0; member < 5; ++member) {
            unit.members << u8(ram_, at + 2 + member);
            unit.cells << u8(ram_, at + 7 + member);
        }
        for (int item = 0; item < 10; ++item)
            unit.supplies << u8(ram_, at + 13 + item);
        result << unit;
    }
    return result;
}
bool SaveDocument::canEditUnits() const {
    return (format_ == Format::Battery && (slot_ == 0 || slot_ == 1)) ||
           (format_ == Format::Pak && slot_ >= 0 && slot_ < pakNotes_.size());
}
QVector<int> SaveDocument::carryableItems(const Project &project) {
    QVector<int> result;
    // Original Army selector BC3B8..BC464 checks resident item getter45420:
    // only nonzero inventory IDs with record byte5 == 0 appear in this list.
    const auto &items = project.records(Table::Consumables);
    for (int id = 1; id < items.size(); ++id)
        if (!project.contentDeleted("consumables", id) && u8(items[id].bytes, 5) == 0)
            result << id;
    return result;
}
int SaveDocument::maximumUnitSupply(int index, int itemSlot) const {
    if (index < 0 || index >= 30 || itemSlot < 0 || itemSlot >= 10)
        throw Error("Choose a valid saved squad item slot");
    if (!battery())
        return 255;
    if (hasConsumableBag())
        return 254;
    const int at = sourceBase_ + index * 25 + 13 + itemSlot;
    for (const auto &field : codec_)
        if (field.address == at && field.bytes == 1 && !field.sign)
            return (1 << field.bits) - 1;
    return 0;
}
int SaveDocument::unitCarryingCapacity(int index, const ClassData &classes) const {
    for (const auto &unit : units())
        if (unit.index == index) {
            int capacity = 0;
            for (int id : unit.members)
                if (id) {
                    const auto pair = memberClasses(id);
                    capacity += classes.carryingCapacity(pair.first, pair.second);
                }
            return std::min(10, capacity);
        }
    throw Error("Choose an existing saved squad");
}
int SaveDocument::consumableOwned(int id) const {
    int count = 0, references = 0;
    const int cap = bagCapacity();
    for (int row = 0; row < cap; ++row) {
        const int at = address(SaveTable::Consumables, row);
        if (id && u16(ram_, at) == id) {
            count = u8(ram_, at + 3);
            ++references;
        }
    }
    if (references > 1)
        throw Error("This carried item has duplicate inventory entries");
    return count;
}
int SaveDocument::consumableAssigned(int id) const {
    if (!id)
        return 0;
    int count = 0;
    // Resident 41674..41774 includes every player row with flag1, including
    // rows temporarily excluded from the Army menu by flag80.
    for (int unit = 0; unit < 30; ++unit) {
        const int at = sourceBase_ + unit * 25;
        if (u8(ram_, at + 1) & 1)
            for (int slot = 0; slot < 10; ++slot)
                count += u8(ram_, at + 13 + slot) == id;
    }
    return count;
}
int SaveDocument::consumableAvailable(int id) const {
    return std::max(0, consumableOwned(id) - consumableAssigned(id));
}
SaveChange SaveDocument::planUnitSupplies(int index, const QVector<int> &supplies,
                                          const Project &project) const {
    if (!canEditUnits())
        throw Error("Carried-item editing requires a regular battery-save slot");
    const auto list = units();
    const auto it = std::find_if(list.begin(), list.end(),
                                 [&](const auto &unit) { return unit.index == index; });
    if (it == list.end() || supplies.size() != 10)
        throw Error("Choose an existing saved squad and ten carried-item slots");
    const auto allowed = carryableItems(project);
    int count = 0;
    for (int i = 0; i < 10; ++i) {
        const int id = supplies[i];
        if (id != it->supplies[i] && id != 0 && !allowed.contains(id))
            throw Error("Choose an item supported by the Army carrying list");
        count += id != 0;
    }
    QSet<int> checked;
    for (int id : supplies)
        if (id && !checked.contains(id)) {
            checked << id;
            const int added = int(std::count(supplies.begin(), supplies.end(), id)) -
                              int(std::count(it->supplies.begin(), it->supplies.end(), id));
            if (added > 0 && added > consumableAvailable(id))
                throw Error(
                    QString("Item %1 does not have enough unassigned copies in inventory").arg(id));
        }
    const int at = sourceBase_ + index * 25;
    auto record = ram_.mid(at, 25);
    if (supplies != it->supplies && count > unitCarryingCapacity(index, project.classData()))
        throw Error("These carried items exceed the squad's carrying capacity");
    for (int i = 0; i < 10; ++i)
        put8(record, 13 + i, quint8(supplies[i]));
    return planBytes(at, record);
}
int SaveDocument::freeCharacterSlot() const {
    if (!canEditUnits())
        return -1;
    QSet<int> assigned;
    for (int row = 0; row < 30; ++row) {
        const int at = sourceBase_ + row * 25;
        if (u8(ram_, at + 1) & 1)
            for (int i = 0; i < 5; ++i)
                assigned.insert(u8(ram_, at + 2 + i));
    }
    for (int id = 1; id < 100; ++id)
        if (!u8(ram_, save_detail::roster + id * save_detail::stride + 17) && !assigned.contains(id))
            return id;
    return -1;
}
QString SaveDocument::randomCharacterName(const Rom &rom, const ClassData &classes, int classId,
                                          quint32 seed, const QString &previous,
                                          const NameTables *source) const {
    if (classId < 1 || classId >= classes.entries().size())
        throw Error("Choose an available class");
    QByteArray table, record(56, 0);
    for (const auto &entry : classes.entries())
        table += entry.record;
    put8(record, 17, quint8(classId));
    put8(record, 18, quint8(classes.initialCurrentClass(classId)));
    const auto random = [](void *context) -> uint32_t {
        auto &state = *static_cast<quint32 *>(context);
        state = state * 1664525U + 1013904223U;
        return state >> 1;
    };
    if (!lordly_character_initialize(
            reinterpret_cast<uint8_t *>(record.data()), 1,
            reinterpret_cast<const uint8_t *>(table.constData()),
            unsigned(classes.entries().size()), nullptr, 0, random, &seed))
        throw Error("The class cannot initialize a character");
    const int pool = u8(record, 20);
    if (pool > 2)
        throw Error("This class has no supported random-name list");
    // Accepted 00041c20 selects one of these three resources with character +14.
    const auto lists = source ? *source : NameTables(rom);
    QStringList names, unused;
    QSet<QString> used;
    for (int id : rows(SaveTable::Characters))
        used.insert(value(SaveTable::Characters, id, "name").toString());
    for (int i = 0; i < lists.randomCount(pool); ++i) {
        const auto name = lists.randomName(pool, i);
        if (name == previous)
            continue;
        names << name;
        if (!used.contains(name))
            unused << name;
    }
    const auto &choices = unused.isEmpty() ? names : unused;
    if (choices.isEmpty())
        throw Error("The name list has no alternative name");
    return choices[random(&seed) % choices.size()];
}
SaveChange SaveDocument::planCreateCharacter(int classId, const QString &name,
                                             const ClassData &classes, quint32 seed, int level,
                                             const ItemData *items) const {
    if (!canEditUnits())
        throw Error("Character creation requires a regular battery-save slot");
    const int id = freeCharacterSlot();
    if (id < 0)
        throw Error("There is no unassigned empty character slot in this save");
    if (classId < 1 || classId >= classes.entries().size() || classId >= classCount_)
        throw Error("Choose a class present in the current ROM project");
    if (level < 1 || level > 99 || (level > 1 && !items))
        throw Error("Choose a level from 1 to 99; growth requires the current project's items");
    QByteArray record(save_detail::stride, 0), table, equipment;
    record[17] = char(classId);
    record[18] = char(classes.initialCurrentClass(classId));
    record[52] = char(id);
    for (const auto &entry : classes.entries())
        table += entry.record;
    if (items)
        for (const auto &entry : items->entries())
            equipment += entry.record;
    const auto random = [](void *context) -> uint32_t {
        auto &state = *static_cast<quint32 *>(context);
        state = state * 1664525U + 1013904223U;
        return state >> 1;
    };
    if (!lordly_character_initialize(reinterpret_cast<uint8_t *>(record.data()), unsigned(level),
                                     reinterpret_cast<const uint8_t *>(table.constData()),
                                     unsigned(classes.entries().size()),
                                     reinterpret_cast<const uint8_t *>(equipment.constData()),
                                     unsigned(equipment.size() / 32), random, &seed))
        throw Error("The class has an invalid starting, growth or equipment reference");
    if (u8(record, 20) > 7 || u8(record, 26) > 4 || u8(record, 27) > 100 || u8(record, 40) > 100 ||
        !u16(record, 22))
        throw Error(
            "The class has unsupported starting body, element, alignment, luck or HP values");
    for (int at : {22, 28, 30, 32, 34, 36, 38})
        if (u16(record, at) > 999)
            throw Error("The class has a starting stat above 999");
    auto candidate = *this;
    candidate.apply(
        candidate.planBytes(save_detail::roster + id * save_detail::stride, record), true);
    candidate.apply(candidate.planEdit(SaveTable::Characters, id, "name", name), true);
    return difference(candidate.data_, slotOffset(slot_), slotSize(slot_));
}
SaveChange SaveDocument::planRemoveCharacter(int id) const {
    if (!canEditUnits())
        throw Error("Character removal requires a regular battery-save slot");
    if (!reserveMembers().contains(id))
        throw Error("Move the character out of their squad before removing them from the roster");
    for (int row = 0; row < 30; ++row) {
        const int at = sourceBase_ + row * 25;
        if (u8(ram_, at + 1) & 1)
            for (int i = 0; i < 5; ++i)
                if (u8(ram_, at + 2 + i) == id)
                    throw Error("A saved squad still references this character");
    }
    return planBytes(save_detail::roster + id * save_detail::stride,
                     QByteArray(save_detail::stride, 0));
}
QVector<int> SaveDocument::reserveMembers() const {
    if (!canEditUnits())
        return {}; // Active runtime squads may have cleared their saved assignment rows.
    QSet<int> assigned;
    for (const auto &unit : units())
        for (int id : unit.members)
            assigned.insert(id);
    QVector<int> result;
    // Army C1770..C17F0 discovers characters by nonzero primary class. Squad
    // loading marks assignments separately; reserve membership has no saved bit.
    for (int id = 1; id < 100; ++id)
        if (u8(ram_, save_detail::roster + id * save_detail::stride + 17) && !assigned.contains(id) &&
            !(u8(ram_, save_detail::roster + id * save_detail::stride + 51) & 2))
            result << id;
    return result;
}
QVector<int> SaveDocument::newUnitLeaders(const ClassData &classes) const {
    QVector<int> result;
    for (int id : reserveMembers()) {
        const int at = save_detail::roster + id * save_detail::stride;
        const auto pair = memberClasses(id);
        // Army selection mode3 at C063C..C06B0: command type, assignment,
        // present primary class, status bit4 clear and positive current HP.
        if (pair.first < classes.entries().size() && pair.second < classes.entries().size() &&
            classes.commandType(pair.first, pair.second) && !(u8(ram_, at + 51) & 4) &&
            u16(ram_, at + 24))
            result << id;
    }
    return result;
}
SaveChange SaveDocument::planCreateUnit(int leader, int cell, const ClassData &classes) const {
    if (!canEditUnits())
        throw Error("Squad creation requires a regular battery-save slot");
    if (cell < 0 || cell > 8 || !newUnitLeaders(classes).contains(leader))
        throw Error("Choose an available reserve leader with command ability and positive HP");
    const auto list = units();
    if (list.size() >= 30)
        throw Error("All thirty player squads are in use");
    QSet<int> labels, ranks;
    for (const auto &unit : list) {
        const int rank = u8(ram_, activeSourceBase_ + unit.index);
        if (unit.label < 1 || unit.label > 30 || labels.contains(unit.label) ||
            rank >= list.size() || ranks.contains(rank))
            throw Error("Existing squad numbers or Army order are inconsistent; resolve them "
                        "before creating a squad");
        labels << unit.label;
        ranks << rank;
    }
    int index = 0, label = 1;
    while (index < 30 && (u8(ram_, sourceBase_ + index * 25 + 1) & 1))
        ++index;
    if (index == 30)
        throw Error("No free saved player-squad record is available");
    while (labels.contains(label))
        ++label;
    SaveUnit unit;
    unit.index = index;
    unit.label = label;
    unit.members = {leader, 0, 0, 0, 0};
    unit.cells = {cell, 0, 0, 0, 0};
    validateFormation(unit, classes);
    // New-squad commit B75C8..B77F0 sets first unused number, zero Unity,
    // tactic and supplies. The persistent writer clears its newly allocated row.
    QByteArray record(25, 0);
    put8(record, 0, quint8(label));
    put8(record, 1, 1);
    put8(record, 2, quint8(leader));
    put8(record, 7, quint8(cell));
    put8(record, 24, quint8(unitMovementType(unit, classes)));
    auto candidate = *this;
    candidate.apply(candidate.planBytes(sourceBase_ + index * 25, record), true);
    const int flag = save_detail::roster + leader * save_detail::stride + 51;
    candidate.apply(candidate.planBytes(flag, QByteArray(1, char(u8(ram_, flag) | 2))), true);
    // Persistent order is rank indexed by saved record, not a list of record IDs.
    candidate.apply(
        candidate.planBytes(activeSourceBase_ + index, QByteArray(1, char(list.size()))), true);
    return difference(candidate.data_, slotOffset(slot_), slotSize(slot_));
}
SaveChange SaveDocument::planRecruitUnit(int classId, const QString &name, int cell,
                                         const ClassData &classes, quint32 seed, int level,
                                         const ItemData *items) const {
    auto candidate = *this;
    const int leader = candidate.freeCharacterSlot();
    candidate.apply(candidate.planCreateCharacter(classId, name, classes, seed, level, items), true);
    candidate.apply(candidate.planCreateUnit(leader, cell, classes), true);
    // Validate both operations before changing the loaded save; one Undo restores
    // the character, assignment, squad number and Army ordering together.
    return difference(candidate.data_, slotOffset(slot_), slotSize(slot_));
}
SaveChange SaveDocument::planDisbandUnit(int index) const {
    if (!canEditUnits())
        throw Error("Squad disbanding requires a regular battery-save slot");
    const auto list = units();
    const auto found = std::find_if(list.begin(), list.end(),
                                    [&](const auto &unit) { return unit.index == index; });
    if (found == list.end())
        throw Error("Choose an existing saved squad");
    const int at = sourceBase_ + index * 25, leader = found->members[0];
    if (leader < 1 || leader >= 100)
        throw Error("The squad needs a valid ordinary leader before disbanding");
    if (lordly_army_fixed_leader(quint8(leader), quint8(memberClasses(leader).first)))
        throw Error("The game keeps this character's class as a fixed squad leader");
    bool legion = false;
    for (int row = 0; row < 10; ++row) {
        const int base = 0x1969b8 + row * 11;
        if (u8(ram_, base + 1) & 1)
            for (int slot = 0; slot < 5; ++slot)
                legion |= u8(ram_, base + 2 + slot) == index;
    }
    if (legion)
        throw Error(
            "This squad belongs to a legion; its legion links must be updated before disbanding");
    QSet<int> ranks;
    for (const auto &unit : list) {
        const int rank = u8(ram_, activeSourceBase_ + unit.index);
        if (rank >= list.size() || ranks.contains(rank))
            throw Error(
                "Existing Army order is inconsistent; resolve it before disbanding a squad");
        ranks << rank;
    }
    int pool = reserveSoldiers();
    for (int member : found->members)
        if (member) {
            memberClasses(member);
            int references = 0;
            for (const auto &unit : list)
                references += int(std::count(unit.members.begin(), unit.members.end(), member));
            if (references != 1 ||
                (member < 100 && member != leader &&
                 (u8(ram_, save_detail::roster + member * save_detail::stride + 51) & 2)))
                throw Error("A member has conflicting squad or leader membership");
            if (member >= 100)
                pool += soldiersInGroup(member);
        }
    if (pool > 255)
        throw Error("Disbanding these groups would overflow the saved Soldier reserve");
    auto candidate = *this;
    // The original Army loader already clears saved flag1. Disband empties the
    // active squad and the writer then skips it, retaining the inactive payload.
    candidate.apply(candidate.planBytes(at + 1, QByteArray(1, char(u8(ram_, at + 1) & ~1))), true);
    const int flag = save_detail::roster + leader * save_detail::stride + 51;
    candidate.apply(candidate.planBytes(flag, QByteArray(1, char(u8(ram_, flag) & ~2))), true);
    for (int member : found->members)
        if (member >= 100) {
            candidate.apply(candidate.planBytes(0x190f84 + (member - 100) * 2, QByteArray(2, 0)),
                            true);
            candidate.apply(candidate.planBytes(0x191074 + member - 100, QByteArray(1, 0)), true);
        }
    candidate.apply(candidate.planBytes(0x190f81, QByteArray(1, char(pool))), true);
    auto order = ram_.mid(activeSourceBase_, 30);
    const int prior = u8(order, index);
    for (const auto &unit : list)
        if (u8(order, unit.index) > prior)
            put8(order, unit.index, quint8(u8(order, unit.index) - 1));
    put8(order, index, 31);
    candidate.apply(candidate.planBytes(activeSourceBase_, order), true);
    // Owned consumables already include carried copies. Clearing membership
    // releases their assignment on the next native inventory rebuild.
    return difference(candidate.data_, slotOffset(slot_), slotSize(slot_));
}
int SaveDocument::reserveSoldiers() const {
    return u8(ram_, 0x190f81);
}
int SaveDocument::soldiersInGroup(int member) const {
    if (member < 100 || member >= 220)
        throw Error("Choose a known Soldier group");
    return lordly_soldier_count(u16(ram_, 0x190f84 + (member - 100) * 2), u16(ram_, 0x190f82));
}
int SaveDocument::soldierGroupMaxHp() const {
    return u16(ram_, 0x190f82);
}
int SaveDocument::soldierGroupHp(int member) const {
    if (member < 100 || member >= 220)
        throw Error("Choose a known Soldier group");
    return u16(ram_, 0x190f84 + (member - 100) * 2);
}
int SaveDocument::soldierGroupStatus(int member) const {
    if (member < 100 || member >= 220)
        throw Error("Choose a known Soldier group");
    return u8(ram_, 0x191074 + (member - 100));
}
SaveChange SaveDocument::planSetSoldierGroup(int member, int hp, int status) const {
    if (member < 100 || member >= 220)
        throw Error("Choose a known Soldier group");
    if (hp < 0 || hp > 999 || status < 0 || status > 7)
        throw Error("Soldier group HP must be 0..999 and status must be 0..7");
    auto candidate = *this;
    QByteArray hpBytes(2, 0);
    put16(hpBytes, 0, quint16(hp));
    candidate.apply(candidate.planBytes(0x190f84 + (member - 100) * 2, hpBytes), true);
    candidate.apply(candidate.planBytes(0x191074 + (member - 100), QByteArray(1, char(status))), true);
    return difference(candidate.data_, battery() ? slotOffset(slot_) : 0,
                      battery() ? slotSize(slot_) : int(data_.size()));
}
SaveChange SaveDocument::planSetReserveSoldiers(int count, int groupMaxHp) const {
    if (!canEditUnits())
        throw Error("Soldier reserve changes require a regular battery-save slot");
    if (count < 0 || count > 99)
        throw Error("Reserve Soldiers must be between 0 and 99");
    auto candidate = *this;
    if (!u8(ram_, save_detail::roster + 17)) {
        candidate.apply(candidate.planBytes(save_detail::roster + 17, QByteArray(2, char(1))), true);
    }
    const int nextMaxHp =
        groupMaxHp > 0 ? groupMaxHp : (u16(ram_, 0x190f82) ? int(u16(ram_, 0x190f82)) : 300);
    if (nextMaxHp < 3 || nextMaxHp > 999)
        throw Error("Soldier group maximum HP must be between 3 and 999");
    QByteArray maxHpBytes(2, 0);
    put16(maxHpBytes, 0, quint16(nextMaxHp));
    candidate.apply(candidate.planBytes(0x190f82, maxHpBytes), true);
    candidate.apply(candidate.planBytes(0x190f81, QByteArray(1, char(count))), true);
    return difference(candidate.data_, slotOffset(slot_), slotSize(slot_));
}
SaveChange SaveDocument::planSoldierGroup(int toUnit, int cell, const ClassData &classes) const {
    if (!canEditUnits())
        throw Error("Soldier reserve changes require a regular battery-save slot");
    if (cell < 0 || cell > 8 || !reserveSoldiers())
        throw Error("Choose an empty cell with Soldiers available in reserve");
    const auto list = units();
    const auto found = std::find_if(list.begin(), list.end(),
                                    [&](const auto &unit) { return unit.index == toUnit; });
    if (found == list.end())
        throw Error("Choose an existing saved squad");
    auto to = *found;
    int empty = -1;
    for (int i = 0; i < 5; ++i) {
        if (to.members[i] && to.cells[i] == cell)
            throw Error("The destination formation cell is occupied");
        if (i > 0 && !to.members[i] && empty < 0)
            empty = i;
    }
    if (empty < 0)
        throw Error("The destination squad has no free member slot");
    std::array<uint16_t, 120> hp;
    for (int i = 0; i < 120; ++i)
        hp[i] = u16(ram_, 0x190f84 + i * 2);
    const int id = lordly_soldier_free_id(hp.data());
    if (id >= 220)
        throw Error("Every saved Soldier group slot is in use");
    for (const auto &unit : list)
        if (unit.members.contains(id))
            throw Error("The first free Soldier HP slot is still assigned to a squad; resolve that "
                        "conflict first");
    const int count = std::min(3, reserveSoldiers());
    const auto newHp = lordly_soldier_created_hp(u16(ram_, 0x190f82), uint8_t(count));
    if (!newHp)
        throw Error("The saved Soldier maximum HP cannot create a living group");
    to.members[empty] = id;
    to.cells[empty] = cell;
    auto candidate = *this;
    QByteArray health(2, 0);
    put16(health, 0, newHp);
    candidate.apply(candidate.planBytes(0x190f84 + (id - 100) * 2, health), true);
    candidate.apply(candidate.planBytes(0x191074 + id - 100, QByteArray(1, 0)), true);
    candidate.apply(candidate.planBytes(0x190f81, QByteArray(1, char(reserveSoldiers() - count))),
                    true);
    candidate.apply(candidate.planMembershipChange({to}, classes, false), true);
    return difference(candidate.data_, slotOffset(slot_), slotSize(slot_));
}
} // namespace lordly
