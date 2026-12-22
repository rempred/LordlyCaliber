#include "engine/save_document_internal.h"
#include "engine/class_data.h"
#include "game/army/leader.h"
#include <QPair>
#include <QSet>
#include <algorithm>
#include <cstdlib>
#include <utility>

namespace lordly {
QPair<int, int> SaveDocument::memberClasses(int id) const {
    if (id <= 0 || id >= 220)
        throw Error("Formation editing for unknown member IDs is not supported");
    // Original Army placement C2FEC..C3044 supplies pair1/1 for Soldier groups.
    // The saved HP/companion arrays contain120 entries, member IDs100..219.
    if (id >= 100)
        return {1, 1};
    const int at = save_detail::roster + id * save_detail::stride, primary = u8(ram_, at + 17);
    if (!primary)
        throw Error("Squad member refers to an unavailable character");
    return {primary, u8(ram_, at + 18)};
}
QPair<int, int> SaveDocument::memberRuntimeClasses(int id) const {
    if (id < 100)
        return memberClasses(id);
    if (id >= 220)
        throw Error("Unknown special member classes are not supported");
    // Army movement uses character record0 for Soldiers; capacity uses pair1/1.
    return {u8(ram_, save_detail::roster + 17), u8(ram_, save_detail::roster + 18)};
}
void SaveDocument::validateFormation(const SaveUnit &unit, const ClassData &classes) const {
    if (unit.members.size() != 5 || unit.cells.size() != 5 || unit.members[0] < 1 ||
        unit.members[0] >= 100)
        throw Error("A saved squad needs an ordinary character as its leader");
    QSet<int> occupied, members;
    QVector<QPair<int, int>> sizes;
    int capacity = 0;
    for (int i = 0; i < 5; ++i) {
        const int id = unit.members[i], cell = unit.cells[i];
        if (!id)
            continue;
        if (members.contains(id))
            throw Error("A member cannot occupy two formation cells");
        members.insert(id);
        const auto pair = memberClasses(id);
        if (cell < 0 || cell > 8 || occupied.contains(cell))
            throw Error("Each member needs a different formation cell");
        occupied.insert(cell);
        const int size = classes.unitSize(pair.first, pair.second);
        if (size > 2)
            throw Error("Squad member uses an unknown class size");
        capacity += size == 2 ? 2 : 1;
        sizes << qMakePair(cell, size);
    }
    if (capacity > 5)
        throw Error("Squad exceeds its five formation places");
    for (const auto &a : sizes)
        if (a.second == 2)
            for (const auto &b : sizes)
                if (a.first != b.first && std::abs(a.first / 3 - b.first / 3) <= 1 &&
                    std::abs(a.first % 3 - b.first % 3) <= 1)
                    throw Error("A large member needs adjacent formation cells clear");
}
SaveChange SaveDocument::planUnitEdit(int index, const QVector<int> &cells, int unity, int tactic,
                                      const ClassData &classes) const {
    if (!canEditUnits())
        throw Error("Squad edits require a regular battery-save slot; active runtime copies are "
                    "not yet coordinated");
    const auto list = units();
    const auto it = std::find_if(list.begin(), list.end(),
                                 [&](const auto &unit) { return unit.index == index; });
    if (it == list.end() || cells.size() != 5)
        throw Error("Choose an existing saved squad");
    const auto &unit = *it;
    if ((unity != unit.unity && (unity < 0 || unity > 100)) ||
        (tactic != unit.tactic && (tactic < 0 || tactic > 3)))
        throw Error("Unity must be 0–100 and the tactic must be one of the four game choices");
    if (cells != unit.cells) {
        for (int i = 0; i < 5; ++i)
            if (!unit.members[i] && cells[i] != unit.cells[i])
                throw Error("Preserve the unused member's formation byte");
        auto changed = unit;
        changed.cells = cells;
        validateFormation(changed, classes);
    }
    const int at = sourceBase_ + index * 25;
    auto record = ram_.mid(at, 25);
    for (int i = 0; i < 5; ++i)
        put8(record, 7 + i, quint8(cells[i]));
    put8(record, 12, quint8(unity));
    put8(record, 23, quint8(tactic));
    return planBytes(at, record);
}
SaveChange SaveDocument::planUnitLeader(int index, int member, const ClassData &classes) const {
    if (!canEditUnits())
        throw Error("Leader changes require a regular battery-save slot");
    if (member < 1 || member > 4)
        throw Error("Choose an ordinary nonleader member of this squad");
    const auto list = units();
    const auto found = std::find_if(list.begin(), list.end(),
                                    [&](const auto &unit) { return unit.index == index; });
    if (found == list.end())
        throw Error("Choose an existing saved squad");
    auto unit = *found;
    const int prior = unit.members[0], next = unit.members[member];
    if (prior < 1 || prior >= 100 || next < 1 || next >= 100 || prior == next)
        throw Error("Both leaders must be ordinary characters present in the squad");
    const auto oldClasses = memberClasses(prior), newClasses = memberClasses(next);
    if (!classes.commandType(newClasses.first, newClasses.second) ||
        (u8(ram_, save_detail::roster + next * save_detail::stride + 51) & 4) ||
        !u16(ram_, save_detail::roster + next * save_detail::stride + 24))
        throw Error("Choose a living, capable member whose class can lead a squad");
    if (lordly_army_fixed_leader(quint8(prior), quint8(oldClasses.first)))
        throw Error("The game keeps this character's class as a fixed squad leader");
    for (int id : {prior, next}) {
        int references = 0;
        for (const auto &saved : list)
            references += int(std::count(saved.members.begin(), saved.members.end(), id));
        if (references != 1)
            throw Error("A selected character has conflicting squad membership");
    }
    const int oldAt = save_detail::roster + prior * save_detail::stride + 51,
              newAt = save_detail::roster + next * save_detail::stride + 51;
    if (u8(ram_, newAt) & 2)
        throw Error("The selected member already has a conflicting leader flag");
    const int at = sourceBase_ + index * 25;
    bool commander = false;
    for (int row = 0; row < 10; ++row) {
        const int legion = 0x1969b8 + row * 11;
        commander |= (u8(ram_, legion + 1) & 1) && u8(ram_, legion + 2) == index;
    }
    if (commander && classes.commandType(newClasses.first, newClasses.second) != 2)
        throw Error(
            "This squad commands a legion; its replacement leader must have command type 2");
    validateFormation(unit, classes);
    QVector<QPair<int, int>> others;
    for (int i = 0; i < 5; ++i)
        if (unit.members[i] && i != member)
            others << qMakePair(unit.cells[i], unit.members[i]);
    std::sort(others.begin(), others.end());
    auto record = ram_.mid(at, 25);
    // The native writer puts the leader first, then other occupied grid cells.
    for (int i = 0; i < 5; ++i) {
        put8(record, 2 + i,
             i == 0               ? quint8(next)
             : i <= others.size() ? quint8(others[i - 1].second)
                                  : quint8(0));
        put8(record, 7 + i,
             i == 0               ? quint8(unit.cells[member])
             : i <= others.size() ? quint8(others[i - 1].first)
                                  : quint8(0));
    }
    put8(record, 24, quint8(unitMovementType(unit, classes)));
    auto candidate = *this;
    candidate.apply(candidate.planBytes(at, record), true);
    candidate.apply(candidate.planBytes(oldAt, QByteArray(1, char(u8(ram_, oldAt) & ~2))), true);
    candidate.apply(candidate.planBytes(newAt, QByteArray(1, char(u8(ram_, newAt) | 2))), true);
    candidate.updateLegionsForUnits({index}, classes);
    return difference(candidate.data_, save_detail::recordOffset(slot_, batteryFormat_),
                      slotSize(slot_));
}
void SaveDocument::validateTransferMember(int id, const QVector<SaveUnit> &list) const {
    if (id < 1 || id >= 220)
        throw Error("Choose an ordinary character or known Soldier group");
    memberClasses(id);
    int references = 0;
    for (const auto &unit : list)
        references += int(std::count(unit.members.begin(), unit.members.end(), id));
    if (references != 1 ||
        (id < 100 && (u8(ram_, save_detail::roster + id * save_detail::stride + 51) & 2)))
        throw Error("Selected member has conflicting squad or leader membership");
    if (id >= 100 && !u16(ram_, 0x190f84 + (id - 100) * 2))
        throw Error("The selected Soldier group has no saved HP; resolve its assignment first");
}
SaveChange SaveDocument::planUnitSwap(int fromUnit, int fromMember, int toUnit, int toMember,
                                      const ClassData &classes) const {
    if (!canEditUnits())
        throw Error("Member swaps require a regular battery-save slot");
    if (fromUnit == toUnit || fromMember < 1 || fromMember > 4 || toMember < 1 || toMember > 4)
        throw Error("Choose nonleader members from two different squads");
    const auto list = units();
    const auto find = [&](int index) {
        const auto it =
            std::find_if(list.begin(), list.end(), [&](const auto &u) { return u.index == index; });
        if (it == list.end())
            throw Error("Choose an existing saved squad");
        return *it;
    };
    auto from = find(fromUnit), to = find(toUnit);
    const int firstId = from.members[fromMember], secondId = to.members[toMember];
    for (int id : {firstId, secondId})
        validateTransferMember(id, list);
    std::swap(from.members[fromMember], to.members[toMember]);
    // Direct Army exchange B7978..B7B5C and commit D6FA8..D7030 retain Unity.
    return planMembershipChange({from, to}, classes, false);
}
SaveChange SaveDocument::planUnitTransfer(int fromUnit, int fromMember, int toUnit, int cell,
                                          const ClassData &classes) const {
    if (!canEditUnits())
        throw Error("Member moves require a regular battery-save slot");
    if (fromUnit == toUnit || fromMember < 1 || fromMember > 4 || cell < 0 || cell > 8)
        throw Error("Choose a nonleader member and an empty cell in another squad");
    const auto list = units();
    auto find = [&](int index) {
        const auto it =
            std::find_if(list.begin(), list.end(), [&](const auto &u) { return u.index == index; });
        if (it == list.end())
            throw Error("Choose an existing saved squad");
        return *it;
    };
    auto from = find(fromUnit), to = find(toUnit);
    const int id = from.members[fromMember];
    validateTransferMember(id, list);
    int empty = -1;
    for (int i = 0; i < 5; ++i) {
        if (to.members[i] && to.cells[i] == cell)
            throw Error("The destination formation cell is occupied");
        if (i > 0 && !to.members[i] && empty < 0)
            empty = i;
    }
    if (empty < 0)
        throw Error("The destination squad has no free member slot");
    from.members[fromMember] = 0;
    from.cells[fromMember] = 0;
    to.members[empty] = id;
    to.cells[empty] = cell;
    // Direct Army exchange B7978..B7B5C and commit D6FA8..D7030 retain Unity.
    return planMembershipChange({from, to}, classes, false);
}
SaveChange SaveDocument::planToReserve(int fromUnit, int fromMember,
                                       const ClassData &classes) const {
    if (!canEditUnits())
        throw Error("Reserve moves require a regular battery-save slot");
    if (fromMember < 1 || fromMember > 4)
        throw Error("Choose a nonleader member to return to reserve");
    const auto list = units();
    const auto found = std::find_if(list.begin(), list.end(),
                                    [&](const auto &unit) { return unit.index == fromUnit; });
    if (found == list.end())
        throw Error("Choose an existing saved squad");
    auto from = *found;
    const int id = from.members[fromMember];
    if (id < 1 || id >= 220)
        throw Error("Choose an ordinary character or known Soldier group");
    memberClasses(id); // A dangling squad reference must not become a missing reserve character.
    int references = 0;
    for (const auto &unit : list)
        references += int(std::count(unit.members.begin(), unit.members.end(), id));
    if (references != 1 ||
        (id < 100 && (u8(ram_, save_detail::roster + id * save_detail::stride + 51) & 2)))
        throw Error("Selected character has conflicting squad or leader membership");
    from.members[fromMember] = 0;
    from.cells[fromMember] = 0;
    if (id < 100)
        return planMembershipChange({from}, classes);
    const int count = soldiersInGroup(id), pool = reserveSoldiers();
    if (pool + count > 255)
        throw Error("Returning this group would overflow the saved Soldier reserve");
    auto candidate = *this;
    candidate.apply(candidate.planMembershipChange({from}, classes, false), true);
    candidate.apply(candidate.planBytes(0x190f84 + (id - 100) * 2, QByteArray(2, 0)), true);
    candidate.apply(candidate.planBytes(0x191074 + id - 100, QByteArray(1, 0)), true);
    candidate.apply(candidate.planBytes(0x190f81, QByteArray(1, char(pool + count))), true);
    return difference(candidate.data_, save_detail::recordOffset(slot_, batteryFormat_),
                      slotSize(slot_));
}
SaveChange SaveDocument::planFromReserve(int member, int toUnit, int cell,
                                         const ClassData &classes) const {
    if (!canEditUnits())
        throw Error("Reserve moves require a regular battery-save slot");
    if (!reserveMembers().contains(member) || cell < 0 || cell > 8)
        throw Error("Choose an ordinary reserve character and an empty formation cell");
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
    to.members[empty] = member;
    to.cells[empty] = cell;
    return planMembershipChange({to}, classes);
}
int SaveDocument::unitMovementType(const SaveUnit &unit, const ClassData &classes) const {
    // Army ROMBD154..BD268 obtains five class-derived types; Soldiers use
    // character record0 here, distinct from their formation size pair1/1.
    QVector<QPair<int, int>> members;
    for (int id : unit.members)
        if (id)
            members << memberRuntimeClasses(id);
    return classes.unitMovementType(members, movementOrder_);
}
SaveChange SaveDocument::planMembershipChange(const QVector<SaveUnit> &changed,
                                              const ClassData &classes, bool resetUnity) const {
    auto candidate = *this;
    for (const auto &unit : changed) {
        validateFormation(unit, classes);
        int capacity = 0, carried = 0;
        for (int id : unit.members)
            if (id) {
                const auto pair = memberClasses(id);
                capacity += classes.carryingCapacity(pair.first, pair.second);
            }
        const int at = sourceBase_ + unit.index * 25;
        auto record = ram_.mid(at, 25);
        for (int i = 13; i < 23; ++i)
            carried += u8(record, i) != 0;
        if (carried > capacity)
            throw Error("The changed squad would not have room for its carried items");
        for (int i = 0; i < 5; ++i) {
            put8(record, 2 + i, quint8(unit.members[i]));
            put8(record, 7 + i, quint8(unit.cells[i]));
        }
        // Ordinary reserve removal B7FC8 and placement B8294..B82A8 clear Unity.
        // The membership finalizer then recalculates active+29 -> saved+24.
        if (resetUnity)
            put8(record, 12, 0);
        put8(record, 24, quint8(unitMovementType(unit, classes)));
        candidate.apply(candidate.planBytes(at, record), true);
    }
    QVector<int> affected;
    for (const auto &unit : changed)
        affected << unit.index;
    candidate.updateLegionsForUnits(affected, classes);
    return difference(candidate.data_, save_detail::recordOffset(slot_, batteryFormat_),
                      slotSize(slot_));
}
} // namespace lordly
