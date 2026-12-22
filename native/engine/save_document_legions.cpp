#include "engine/save_document_internal.h"
#include "engine/class_data.h"
#include <QSet>
#include <algorithm>

namespace lordly {
QVector<SaveLegion> SaveDocument::legions() const {
    QVector<SaveLegion> result;
    for (int i = 0; i < 10; ++i) {
        const int at = 0x1969b8 + i * 11;
        if ((u8(ram_, at + 1) & 0x81) != 1)
            continue;
        SaveLegion legion;
        legion.index = i;
        legion.label = u8(ram_, at);
        for (int slot = 0; slot < 5; ++slot)
            legion.units << u8(ram_, at + 2 + slot);
        result << legion;
    }
    return result;
}
SaveLegion SaveDocument::editableLegion(int index) const {
    if (!canEditUnits())
        throw Error("Legion changes require a regular battery-save slot");
    const auto all = legions();
    const auto found = std::find_if(all.begin(), all.end(),
                                    [&](const auto &legion) { return legion.index == index; });
    if (found == all.end())
        throw Error("Choose an existing saved legion");
    const auto squads = units();
    QSet<int> members;
    for (int id : found->units)
        if (id != 255) {
            if (id < 0 || id >= 30 || members.contains(id) ||
                std::none_of(
                    squads.begin(), squads.end(),
                    [&](const auto &unit) { return unit.index == id; }))
                throw Error("The legion has an invalid or duplicate squad reference");
            for (int row = 0; row < 10; ++row) {
                const int base = 0x1969b8 + row * 11;
                if (row != index && (u8(ram_, base + 1) & 1))
                    for (int slot = 0; slot < 5; ++slot)
                        if (u8(ram_, base + 2 + slot) == id)
                            throw Error("A squad is assigned to more than one legion");
            }
            members << id;
        }
    if (found->units[0] == 255 || members.isEmpty())
        throw Error("The legion has no command squad");
    return *found;
}
SaveChange SaveDocument::planDisbandLegion(int index) const {
    editableLegion(index);
    const auto all = legions();
    QSet<int> present, ordered;
    for (const auto &legion : all)
        present << legion.index;
    QVector<int> order;
    // Normal-save descriptor stores six three-bit Legion order entries, empty7.
    // Army runtime uses ten byte entries, emptyFF; its general record table has ten rows.
    for (int slot = 0; slot < 6; ++slot) {
        const int id = u8(ram_, 0x193ab0 + slot);
        if (id == 7)
            continue;
        if (!present.contains(id) || ordered.contains(id))
            throw Error("Saved legion order is inconsistent");
        ordered << id;
        if (id != index)
            order << id;
    }
    if (ordered != present)
        throw Error("Saved legion order cannot represent every active legion");
    auto candidate = *this;
    const int flag = 0x1969b8 + index * 11 + 1;
    candidate.apply(candidate.planBytes(flag, QByteArray(1, char(u8(ram_, flag) & ~1))), true);
    // B7164 clears active membership. C1D68 retains prior saved squad flag bits;
    // command restrictions must therefore use live legion references, not bit2.
    QByteArray bytes(6, 7);
    for (int i = 0; i < order.size(); ++i)
        bytes[i] = char(order[i]);
    candidate.apply(candidate.planBytes(0x193ab0, bytes), true);
    return difference(candidate.data_, save_detail::recordOffset(slot_, batteryFormat_),
                      slotSize(slot_));
}
SaveChange SaveDocument::planDetachLegionUnit(int index, int unit) const {
    auto legion = editableLegion(index);
    const int slot = int(legion.units.indexOf(unit));
    if (slot <= 0 || unit == 255)
        throw Error(
            "Choose a follower squad; removing the command squad requires disbanding the legion");
    // B726C shifts the rear entry in the same formation column into slots1/2.
    legion.units[slot] = slot < 3 ? legion.units[slot + 2] : 255;
    if (slot < 3)
        legion.units[slot + 2] = 255;
    return planLegionMembers(legion);
}
QVector<int> SaveDocument::newLegionCommanders(const ClassData &classes) const {
    QVector<int> result;
    if (!canEditUnits())
        return result;
    for (const auto &unit : units()) {
        bool assigned = false;
        for (int row = 0; row < 10; ++row) {
            const int at = 0x1969b8 + row * 11;
            if (u8(ram_, at + 1) & 1)
                for (int slot = 0; slot < 5; ++slot)
                    assigned |= u8(ram_, at + 2 + slot) == unit.index;
        }
        const int leader = unit.members[0];
        if (assigned || leader < 1 || leader >= 100 ||
            (u8(ram_, sourceBase_ + unit.index * 25 + 1) & 4) ||
            (u8(ram_, save_detail::roster + leader * save_detail::stride + 51) & 4) ||
            !u16(ram_, save_detail::roster + leader * save_detail::stride + 24))
            continue;
        try {
            const auto pair = memberClasses(leader);
            if (classes.commandType(pair.first, pair.second) == 2)
                result << unit.index;
        } catch (const Error &) {
            // Unknown character/class references do not qualify as commanders.
        }
    }
    return result;
}
SaveChange SaveDocument::planCreateLegion(int unit, const ClassData &classes) const {
    if (!newLegionCommanders(classes).contains(unit))
        throw Error("Choose an independent, undeployed squad with a living command-type2 leader");
    const auto all = legions();
    if (all.size() >= 6)
        throw Error("The regular save already contains six legions");
    QSet<int> present, labels, ordered;
    for (const auto &legion : all) {
        editableLegion(legion.index);
        if (legion.label < 1 || legion.label > 6 || labels.contains(legion.label))
            throw Error("Existing legion numbers are inconsistent");
        present << legion.index;
        labels << legion.label;
    }
    QByteArray order(6, 7);
    int count = 0;
    for (int slot = 0; slot < 6; ++slot) {
        const int id = u8(ram_, 0x193ab0 + slot);
        if (id == 7)
            continue;
        if (!present.contains(id) || ordered.contains(id))
            throw Error("Saved legion order is inconsistent");
        ordered << id;
        order[count++] = char(id);
    }
    if (ordered != present)
        throw Error("Saved legion order cannot represent every active legion");
    int index = 0;
    while (index < 7 && (u8(ram_, 0x1969b8 + index * 11 + 1) & 1))
        ++index;
    if (index == 7)
        throw Error("No free legion record can be represented by the regular save order");
    int label = 1;
    while (labels.contains(label))
        ++label;
    const auto squads = units();
    const auto commander = std::find_if(squads.begin(), squads.end(),
                                        [&](const auto &row) { return row.index == unit; });
    validateFormation(*commander, classes);
    QByteArray record(11, 0);
    put8(record, 0, quint8(label));
    put8(record, 1, 1);
    put8(record, 2, quint8(unit));
    for (int i = 3; i < 7; ++i)
        put8(record, i, 255);
    put8(record, 8, 1);
    auto candidate = *this;
    candidate.apply(candidate.planBytes(0x1969b8 + index * 11, record), true);
    candidate.legionCapacity(index); // Validate any supporting groups before exposing the change.
    candidate.apply(candidate.planLegionMembers({index, label, {unit, 255, 255, 255, 255}}), true);
    const int flag = sourceBase_ + unit * 25 + 1;
    candidate.apply(candidate.planBytes(flag, QByteArray(1, char(u8(ram_, flag) | 2))), true);
    // Keep a complete unique order. Native C2090 can overwrite an earlier entry
    // when the new active index reuses a hole; its subsequent list repair changes order.
    order[count] = char(index);
    candidate.apply(candidate.planBytes(0x193ab0, order), true);
    return difference(candidate.data_, save_detail::recordOffset(slot_, batteryFormat_),
                      slotSize(slot_));
}
int SaveDocument::legionCapacity(int index) const {
    const auto legion = editableLegion(index);
    const auto squads = units();
    const auto &commander = *std::find_if(squads.begin(), squads.end(), [&](const auto &unit) {
        return unit.index == legion.units[0];
    });
    int capacity = 1;
    QSet<int> groups;
    for (int member : commander.members)
        if (member >= 100) {
            soldiersInGroup(member);
            int references = 0;
            for (const auto &row : squads)
                references += int(std::count(row.members.begin(), row.members.end(), member));
            if (groups.contains(member) || references != 1 ||
                !u16(ram_, 0x190f84 + (member - 100) * 2))
                throw Error("The command squad has an invalid or conflicting Soldier group");
            groups << member;
            ++capacity;
        }
    return capacity;
}
SaveChange SaveDocument::planJoinLegion(int index, int unit, const ClassData &classes) const {
    auto legion = editableLegion(index);
    const auto squads = units();
    const auto found = std::find_if(squads.begin(), squads.end(),
                                    [&](const auto &row) { return row.index == unit; });
    if (found == squads.end())
        throw Error("Choose an existing independent squad");
    for (int row = 0; row < 10; ++row) {
        const int base = 0x1969b8 + row * 11;
        if (u8(ram_, base + 1) & 1)
            for (int slot = 0; slot < 5; ++slot)
                if (u8(ram_, base + 2 + slot) == unit)
                    throw Error("Detach this squad from its current legion first");
    }
    const int count = int(
        std::count_if(legion.units.begin(), legion.units.end(), [](int id) { return id != 255; }));
    if (count >= legionCapacity(index))
        throw Error(
            "The command squad needs one Soldier group for each follower; this legion is full");
    const int leader = found->members[0];
    if (leader < 1 || leader >= 100)
        throw Error("The joining squad needs an ordinary leader");
    memberClasses(leader);
    if ((u8(ram_, sourceBase_ + unit * 25 + 1) & 4) ||
        (u8(ram_, save_detail::roster + leader * save_detail::stride + 51) & 4) ||
        !u16(ram_, save_detail::roster + leader * save_detail::stride + 24))
        throw Error("A deployed squad or incapacitated leader cannot join a legion");
    validateFormation(*found, classes);
    const auto commander = std::find_if(squads.begin(), squads.end(), [&](const auto &row) {
        return row.index == legion.units[0];
    });
    const auto pair = memberClasses(commander->members[0]);
    if (classes.commandType(pair.first, pair.second) != 2)
        throw Error("The legion's command squad requires a leader with command type 2");
    validateFormation(*commander, classes);
    const auto slot = std::find(legion.units.begin() + 1, legion.units.end(), 255);
    if (slot == legion.units.end())
        throw Error("The legion has no empty follower position");
    *slot = unit;
    return planLegionMembers(legion);
}
SaveChange SaveDocument::planLegionMembers(const SaveLegion &legion) const {
    const int index = legion.index;
    const int at = 0x1969b8 + index * 11;
    auto record = ram_.mid(at, 11);
    QVector<int> types;
    int count = 0;
    for (int i = 0; i < 5; ++i) {
        put8(record, 2 + i, quint8(legion.units[i]));
        const int id = legion.units[i];
        const int type = id == 255 ? 0 : u8(ram_, sourceBase_ + id * 25 + 24);
        if (type && !movementOrder_.contains(char(type)))
            throw Error("A legion squad has an unsupported movement type");
        types << type;
        count += id != 255;
    }
    int movement = 7;
    for (auto type : movementOrder_)
        if (types.contains(quint8(type))) {
            movement = quint8(type);
            break;
        }
    put8(record, 9, quint8(movement));
    // BD318 produces11-count; the original normal-save codec stores its low3bits.
    put8(record, 10, quint8((11 - count) & 7));
    return planBytes(at, record);
}
void SaveDocument::updateLegionsForUnits(const QVector<int> &changed, const ClassData &classes) {
    const auto squads = units();
    for (const auto &legion : legions()) {
        if (std::none_of(changed.begin(), changed.end(),
                         [&](int id) { return legion.units.contains(id); }))
            continue;
        const int count = int(std::count_if(legion.units.begin(), legion.units.end(),
                                            [](int id) { return id != 255; }));
        if (count > legionCapacity(legion.index))
            throw Error("This change would leave the legion without enough Soldier groups; detach "
                        "a follower squad first");
        const auto commander = std::find_if(squads.begin(), squads.end(), [&](const auto &row) {
            return row.index == legion.units[0];
        });
        const auto pair = memberClasses(commander->members[0]);
        if (classes.commandType(pair.first, pair.second) != 2)
            throw Error("The legion's command squad requires a leader with command type 2");
        apply(planLegionMembers(legion), true);
    }
}
} // namespace lordly
