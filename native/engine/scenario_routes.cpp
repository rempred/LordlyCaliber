#include "engine/scenarios.h"
#include "engine/squad_route.h"
#include <QSet>

namespace lordly {
namespace {
void index(int row, qsizetype size, const QString &kind) {
    if (row < 0 || row >= size)
        throw Error("Choose an existing " + kind);
}
bool nodeReference(int value, const Eset &e) {
    if (value == 0 || value == 1 || value == 2 || value == 3 || value == 255)
        return true;
    if (value >= 4 && value < 4 + e.nodes.size())
        return true;
    if (value >= 20) {
        const int wake = value - 19;
        return wake == 1 || wake == 2 || wake == 3 || (wake >= 4 && wake < 4 + e.nodes.size());
    }
    return false;
}
bool conditionReference(int value, const Eset &e) {
    return value == 0 ||
           (value >= 1 && value <= e.conditions.size() && u8(e.conditions[value - 1], 1) != 0);
}
bool knownCondition(int kind) {
    return SquadRoute::isEditableConditionKind(kind);
}
bool isKind14Node(const QByteArray &n, const Eset &e) {
    const int id = u8(n, 10);
    return id >= 1 && id <= e.conditions.size() && u8(e.conditions[id - 1], 1) == 14;
}
int activeConditionCount(const Eset &e) {
    int count = 0;
    for (const auto &c : e.conditions)
        if (u8(c, 1) != 0)
            ++count;
    return count;
}
QVector<int> nodeTargets(const QByteArray &n, const Eset &e) {
    QVector<int> values{u8(n, 17)};
    if (isKind14Node(n, e)) {
        values << u8(n, 14) << u8(n, 15) << u8(n, 16);
    } else if (u8(n, 11) == 1 && !u8(n, 13)) {
        values << u8(n, 16);
    }
    return values;
}
QVector<int> conditionTargets(const QByteArray &n, const Eset &e) {
    QVector<int> values{u8(n, 10)};
    const bool k14 = isKind14Node(n, e);
    if (u8(n, 11))
        values << u8(n, 12);
    if (!k14 && u8(n, 13))
        values << u8(n, 14);
    if (!k14 && u8(n, 15))
        values << u8(n, 16);
    return values;
}
} // namespace
std::optional<SquadCommand> Scenarios::squadCommand(int key, int squadRow) const {
    const auto &s = scenario(key);
    index(squadRow, s.layout.deployments.size(), "squad");
    const int row = u8(s.layout.deployments[squadRow], 6) - 4;
    if (row < 0 || row >= s.layout.nodes.size()) return {};
    const auto &n = s.layout.nodes[row];
    // Multi-destination routes, gates and unknown forms remain in Advanced.
    if (n.mid(6) != QByteArray(12, 0)) return {};
    const int act = SquadRoute::action(n);
    if (act < 0 || act == int(SquadBehavior::WaitDormant)) return {};
    const auto behavior = SquadBehavior(act);
    if (!isMovingBehavior(behavior)) {
        if (u8(n, 4) || u8(n, 5)) return {};
        return SquadCommand{behavior};
    }
    if (!u8(n, 4)) return {};
    return SquadCommand{behavior, u8(n, 4), u8(n, 5)};
}
void Scenarios::setSquadCommand(int key, int squadRow, const SquadCommand &command,
                              const ClassData &classes) {
    auto draft = *this;
    const auto &layout = scenario(key).layout;
    index(squadRow, layout.deployments.size(), "squad");
    if (LegionLayout::isFollower(layout, squadRow))
        throw Error("This squad follows a Legion leader. Edit the Legion leader's orders, or "
                    "leave the Legion first.");
    const int action = int(command.behavior);
    quint8 kind = 0, move = 0, wait = 0;
    if (action == int(SquadBehavior::WaitDormant) ||
        !SquadRoute::encodeAction(action, kind, move, wait))
        throw Error("Choose a squad command");
    const bool moving = isMovingBehavior(command.behavior);
    if (moving && (command.x < 1 || command.x > 255 || command.z < 0 || command.z > 255))
        throw Error("Choose a destination: X must be 1 to 255 and Z 0 to 255");
    int row = u8(layout.deployments[squadRow], 6) - 4;
    bool reusable = squadCommand(key, squadRow).has_value();
    for (int i = 0; i < layout.deployments.size(); ++i)
        if (i != squadRow && u8(layout.deployments[i], 6) == row + 4) reusable = false;
    for (const auto &node : layout.nodes)
        if (nodeTargets(node, layout).contains(row + 4)) reusable = false;
    if (!reusable) row = draft.addNode(key, kind, classes);
    QByteArray node(18, 0);
    put8(node, 0, quint8(row + 4));
    put8(node, 1, kind);
    put8(node, 2, move);
    put8(node, 3, wait);
    if (moving) {
        put8(node, 4, quint8(command.x));
        put8(node, 5, quint8(command.z));
    }
    draft.setNode(key, row, node, classes);
    auto deployment = draft.scenario(key).layout.deployments[squadRow];
    put8(deployment, 6, quint8(row + 4));
    draft.setDeployment(key, squadRow, deployment, classes);
    *this = std::move(draft);
}
void Scenarios::validateRoutes(const Scenario &s) const {
    const auto &e = s.layout, &old = original(s.key).layout;
    for (int i = 0; i < e.nodes.size(); ++i) {
        const auto &n = e.nodes[i];
        const auto before = old.nodes.value(i);
        if (u8(n, 0) != 4 + i)
            throw Error("Movement node IDs must follow their row order from 4 through 19");
        const bool added = before.isEmpty();
        const int kind = u8(n, 1);
        if (kind > 2 && (added || n[1] != before[1]))
            throw Error("Choose a known movement node kind");
        if (kind == 0 || kind == 1)
            for (const int at : {2, 3})
                if (u8(n, at) > 2 && (added || n[at] != before[at]))
                    throw Error("Choose a known movement or wait order");
        const bool k14 = isKind14Node(n, e);
        const bool k14Before = !added && isKind14Node(before, old);
        if (u8(n, 11) > 3 && (added || n[11] != before[11]))
            throw Error("Choose a known gate operator");
        if (u8(n, 11) && !u8(n, 12) && (added || n.mid(10, 7) != before.mid(10, 7)))
            throw Error("A compound movement gate needs an existing secondary condition");
        if (!k14 && u8(n, 13) && !u8(n, 14) && (added || n.mid(10, 7) != before.mid(10, 7)))
            throw Error("An extended movement gate operator needs a nonzero third condition");
        if (!k14 && u8(n, 15) && !u8(n, 16) && (added || n.mid(10, 7) != before.mid(10, 7)))
            throw Error("An extended movement gate operator needs a nonzero fourth condition");
        // Preserve unresolved original references. Only new or changed references
        // must resolve; ordinary placement/equipment edits do not reinterpret them.
        for (const int at : {10, 12, 14, 16}) {
            if ((at == 12 && !u8(n, 11)) || (at == 14 && (k14 || !u8(n, 13))) ||
                (at == 16 && (k14 || !u8(n, 15))))
                continue;
            const bool activeBefore =
                !added &&
                (at == 10 ||
                 (at == 12 ? u8(before, 11) != 0
                           : at == 14 ? (!k14Before && u8(before, 13) != 0)
                                      : (!k14Before && u8(before, 15) != 0)));
            if ((!activeBefore || n[at] != before[at]) && !conditionReference(u8(n, at), e))
                throw Error("Movement gate refers to a missing or deleted condition");
        }
        for (const int at : {16, 17}) {
            if (at == 16 && (k14 || u8(n, 11) != 1 || u8(n, 13) != 0))
                continue;
            const bool activeBefore =
                !added && (at == 17 || (!k14Before && u8(before, 11) == 1 && !u8(before, 13)));
            if ((!activeBefore || n[at] != before[at]) && !nodeReference(u8(n, at), e))
                throw Error("Movement route refers to a missing node");
        }
    }
    for (int i = 0; i < e.conditions.size(); ++i) {
        const auto &c = e.conditions[i];
        const auto before = old.conditions.value(i);
        if (u8(c, 0) != i + 1)
            throw Error("Condition IDs must follow their row order from 1 through 16");
        const int kind = u8(c, 1);
        if ((before.isEmpty() || before[1] != c[1]) && kind != 0 && !knownCondition(kind))
            throw Error("Only understood condition kinds can be created; other original records "
                        "are preserved");
        if (kind == 0 && (before.isEmpty() || c != before) && c.mid(2) != QByteArray(8, 0))
            throw Error("Deleted condition tombstones must clear payload bytes");
        if (SquadRoute::isAreaConditionKind(kind) &&
            (before.isEmpty() || c.mid(1, 5) != before.mid(1, 5)) &&
            (u8(c, 2) > u8(c, 4) || u8(c, 3) > u8(c, 5)))
            throw Error("Condition rectangle minimum must not exceed its maximum");
        if (kind == 6 && (before.isEmpty() || c[6] != before[6]) &&
            SquadRoute::stageFlagForSelector(u8(c, 6)) < 0)
            throw Error("Stage event selector must map to a valid stage flag (selectors 1, 6 to 18, or 23)");
        if (kind == 9 && (before.isEmpty() || c[6] != before[6]) && (u8(c, 6) < 1 || u8(c, 6) > 30))
            throw Error("Active-squad threshold must be between 1 and 30");
        if (kind == 22 && (before.isEmpty() || c[6] != before[6]) && u8(c, 6) > 23)
            throw Error("Clock hour trigger must be between 0 and 23");
    }
    for (const auto &row : e.deployments) {
        QByteArray before;
        for (const auto &r : old.deployments)
            if ((u8(r, 0) & 127) == (u8(row, 0) & 127)) {
                before = r;
                break;
            }
        const int start = u8(row, 6);
        if ((before.isEmpty() || row[6] != before[6]) && !nodeReference(start, e))
            throw Error("Initial order refers to a missing movement node");
    }
    int groups = 0, members = 0, previous = 0;
    QSet<int> closedGroups;
    bool groupChanged = e.seed != old.seed;
    if (!groupChanged && e.deployments.size() == old.deployments.size()) {
        for (int r = 0; r < e.deployments.size(); ++r)
            if (e.deployments[r].mid(16, 2) != old.deployments[r].mid(16, 2)) {
                groupChanged = true;
                break;
            }
    } else if (e.deployments.size() != old.deployments.size()) {
        groupChanged = true;
    }
    for (int row = 0; row < e.deployments.size(); ++row) {
        const int group = LegionLayout::groupAt(e, row);
        if (!group) {
            if (previous)
                closedGroups.insert(previous);
            previous = members = 0;
            continue;
        }
        if (group != previous) {
            if (previous)
                closedGroups.insert(previous);
            if (groupChanged && closedGroups.contains(group))
                throw Error("Legion squads must occupy consecutive deployment rows without reusing a group ID across gaps");
            ++groups;
            members = 0;
            previous = group;
        }
        if (++members > LegionLayout::maxMembers || groups > LegionLayout::maxLegions)
            throw Error("Scenarios support at most 9 legions of up to 5 squads each");
    }
}
void Scenarios::setNode(int key, int row, const QByteArray &record, const ClassData &classes) {
    auto next = scenario(key);
    index(row, next.layout.nodes.size(), "movement node");
    if (record.size() != 18 || u8(record, 0) != 4 + row)
        throw Error("Movement node identity is managed by the editor");
    next.layout.nodes[row] = record;
    replace(std::move(next), classes);
}
int Scenarios::addNode(int key, int kind, const ClassData &classes) {
    auto next = scenario(key);
    if (kind < 0 || kind > 2 || next.layout.nodes.size() >= 16)
        throw Error("Choose a known node kind in a scenario with fewer than 16 nodes");
    const int row = int(next.layout.nodes.size()), id = row + 4;
    for (const auto &n : next.layout.nodes)
        if (nodeTargets(n, next.layout).contains(id))
            throw Error("An unresolved original route already uses the next node ID; change that "
                        "reference before adding a node");
    for (const auto &d : next.layout.deployments)
        if (u8(d, 6) == id)
            throw Error("An unresolved initial order already uses the next node ID; change that "
                        "order before adding a node");
    QByteArray record(18, 0);
    put8(record, 0, quint8(id));
    put8(record, 1, quint8(kind));
    record[17] = 1;
    next.layout.nodes << record;
    replace(std::move(next), classes);
    return row;
}
void Scenarios::removeNode(int key, int row, const ClassData &classes) {
    auto next = scenario(key);
    auto &e = next.layout;
    index(row, e.nodes.size(), "movement node");
    const int id = row + 4, oldEnd = int(e.nodes.size()) + 3;
    if (e.nodes.size() == 1 && !e.deployments.isEmpty())
        throw Error("A deployed scenario needs at least one movement node");
    for (const auto &d : e.deployments) {
        const int st = u8(d, 6);
        if (st == id || (st >= 20 && st - 19 == id))
            throw Error("Change squad initial orders before removing their movement node");
    }
    for (int i = 0; i < e.nodes.size(); ++i) {
        if (i == row)
            continue;
        const auto &n = e.nodes[i];
        const auto targets = nodeTargets(n, e);
        if (targets.contains(id) || targets.contains(id + 19))
            throw Error("Change incoming routes before removing this movement node");
        const int target = u8(n, 17);
        if (target > id && target <= oldEnd && target <= e.conditions.size())
            throw Error("A route value overlaps a condition ID; change that reference or remove "
                        "the final node first");
        if (row + 1 < e.nodes.size() && isKind14Node(n, e))
            throw Error("Node removal would renumber a 4-way Kind 14 script; change its references first");
    }
    auto remap = [id, oldEnd](QByteArray &r, int at) {
        const int value = u8(r, at);
        if (value > id && value <= oldEnd)
            put8(r, at, quint8(value - 1));
        else if (value >= 20 && (value - 19) > id && (value - 19) <= oldEnd)
            put8(r, at, quint8(value - 1));
    };
    for (auto &d : e.deployments)
        remap(d, 6);
    e.nodes.removeAt(row);
    for (int i = 0; i < e.nodes.size(); ++i) {
        auto &n = e.nodes[i];
        put8(n, 0, quint8(4 + i));
        remap(n, 17);
        if (!isKind14Node(n, e) && u8(n, 11) == 1 && !u8(n, 13))
            remap(n, 16);
    }
    replace(std::move(next), classes);
}
void Scenarios::setCondition(int key, int row, const QByteArray &record, const ClassData &classes) {
    auto next = scenario(key);
    index(row, next.layout.conditions.size(), "condition");
    if (record.size() != 10 || u8(record, 0) != row + 1)
        throw Error("Condition identity is managed by the editor");
    next.layout.conditions[row] = record;
    replace(std::move(next), classes);
}
void Scenarios::setStepTrigger(int key, int node, int slot, const QByteArray &record,
                               const ClassData &classes, bool create) {
    const auto &e = scenario(key).layout;
    index(node, e.nodes.size(), "route step");
    if (slot < 0 || slot > 3 || SquadRoute::extended(e.nodes[node], &e))
        throw Error("This mission script needs its original trigger rules.");
    if (record.size() != 10 || !knownCondition(u8(record, 1)))
        throw Error("Choose a supported step trigger.");
    const int offset = 10 + slot * 2, id = u8(e.nodes[node], offset);
    int uses = 0;
    // Count even inactive slots: switching a gate back on must not change its predicate.
    for (const auto &n : e.nodes) {
        const bool k14 = isKind14Node(n, e);
        for (int at : {10, 12})
            if (id && u8(n, at) == id)
                ++uses;
        if (!k14) {
            if (id && u8(n, 13) && u8(n, 14) == id)
                ++uses;
            if (id && u8(n, 15) && u8(n, 16) == id)
                ++uses;
        }
    }
    auto next = *this;
    int row = id - 1;
    // Key 13 condition ID 4 is read directly by Highland of Soathon's native camera script
    // (D_801F0EBA bit 3), so keep it isolated unless edited explicitly in Advanced.
    const bool protectedNative = (key == 13 && id == 4);
    const bool tombstoned =
        row >= 0 && row < e.conditions.size() && u8(e.conditions[row], 1) == 0;
    if (create || row < 0 || row >= e.conditions.size() || tombstoned || uses > 1 ||
        protectedNative) {
        if (activeConditionCount(e) >= 16)
            throw Error("All 16 mission trigger slots are in use. This edit needs a separate trigger "
                        "to protect other steps and mission events. Reuse an existing trigger or remove an unused trigger in Manage mission triggers.");
        row = next.addCondition(key, u8(record, 1), classes);
    }
    auto c = record;
    put8(c, 0, quint8(row + 1));
    next.setCondition(key, row, c, classes);
    auto n = next.scenario(key).layout.nodes[node];
    put8(n, offset, quint8(row + 1));
    next.setNode(key, node, n, classes);
    *this = std::move(next);
}
int Scenarios::addCondition(int key, int kind, const ClassData &classes) {
    auto next = scenario(key);
    if (!knownCondition(kind) || activeConditionCount(next.layout) >= 16)
        throw Error(
            "Choose an understood condition kind in a scenario with fewer than 16 active conditions");
    // Recycle any tombstoned (kind == 0) slot whose ID is unreferenced before appending.
    int row = -1;
    for (int i = 0; i < next.layout.conditions.size(); ++i) {
        if (u8(next.layout.conditions[i], 1) != 0)
            continue;
        bool referenced = false;
        for (const auto &n : next.layout.nodes)
            if (conditionTargets(n, next.layout).contains(i + 1)) {
                referenced = true;
                break;
            }
        if (!referenced) {
            row = i;
            break;
        }
    }
    if (row < 0) {
        if (next.layout.conditions.size() >= 16)
            throw Error(
                "Choose an understood condition kind in a scenario with fewer than 16 conditions");
        row = int(next.layout.conditions.size());
    }
    const int id = row + 1;
    for (const auto &n : next.layout.nodes)
        if (conditionTargets(n, next.layout).contains(id))
            throw Error("An unresolved gate already uses the next condition ID; change that "
                        "reference before adding a condition");
    QByteArray record(10, 0);
    put8(record, 0, quint8(id));
    put8(record, 1, quint8(kind));
    if (kind == 9 || kind == 6 || kind == 13 || kind == 15 ||
        SquadRoute::isSiteConditionKind(kind))
        record[6] = 1;
    else if (kind == 22)
        record[6] = 12;
    if (row < next.layout.conditions.size())
        next.layout.conditions[row] = record;
    else
        next.layout.conditions << record;
    next.layout.conditionsPresent = true;
    replace(std::move(next), classes);
    return row;
}
void Scenarios::removeCondition(int key, int row, const ClassData &classes) {
    auto next = scenario(key);
    auto &e = next.layout;
    index(row, e.conditions.size(), "condition");
    const int id = row + 1, oldEnd = int(e.conditions.size());
    QStringList users;
    for (int i = 0; i < e.nodes.size(); ++i) {
        if (!conditionTargets(e.nodes[i], e).contains(id))
            continue;
        const int nodeId = u8(e.nodes[i], 0);
        QStringList squads;
        for (const auto &d : e.deployments)
            if (u8(d, 6) == nodeId)
                squads << QString("Squad %1").arg(u8(d, 0) & 127);
        users << (squads.isEmpty()
                      ? QString("Node %1").arg(nodeId)
                      : QString("Node %1 (%2)").arg(nodeId).arg(squads.join(", ")));
    }
    if (!users.isEmpty())
        throw Error(QString("Condition %1 is still used by %2. Change those movement gates before "
                            "removing it.")
                        .arg(id)
                        .arg(users.join(", ")));
    const bool isOriginal = row < original(key).layout.conditions.size();
    const bool trailing = (row + 1 == e.conditions.size());
    if (trailing) {
        e.conditions.removeLast();
        while (!e.conditions.isEmpty() && u8(e.conditions.last(), 1) == 0)
            e.conditions.removeLast();
        if (e.conditions.isEmpty())
            e.conditionsPresent = original(key).layout.conditionsPresent;
        replace(std::move(next), classes);
        return;
    }
    if (isOriginal) {
        // Tombstone in place (kind = 0) so every surviving original condition keeps its bit index
        // in D_801F0EBA and every surviving gate reference remains valid.
        QByteArray tomb(10, 0);
        put8(tomb, 0, quint8(id));
        e.conditions[row] = tomb;
        replace(std::move(next), classes);
        return;
    }
    for (const auto &n : e.nodes) {
        const int target = u8(n, 17);
        if (target > 1 && target >= id && target <= oldEnd)
            throw Error("A route value overlaps a removed or renumbered condition; change that "
                        "reference or remove the final condition first");
    }
    QVector<bool> k14Nodes;
    k14Nodes.reserve(e.nodes.size());
    for (const auto &n : e.nodes)
        k14Nodes << isKind14Node(n, e);
    e.conditions.removeAt(row);
    while (!e.conditions.isEmpty() && u8(e.conditions.last(), 1) == 0)
        e.conditions.removeLast();
    if (e.conditions.isEmpty())
        e.conditionsPresent = original(key).layout.conditionsPresent;
    for (int i = 0; i < e.conditions.size(); ++i)
        put8(e.conditions[i], 0, quint8(i + 1));
    for (int ni = 0; ni < e.nodes.size(); ++ni) {
        auto &n = e.nodes[ni];
        const bool k14 = k14Nodes[ni];
        for (const int at : {10, 12, 14, 16}) {
            if ((at == 12 && !u8(n, 11)) || (at == 14 && (k14 || !u8(n, 13))) ||
                (at == 16 && (k14 || !u8(n, 15))))
                continue;
            if (u8(n, at) > id && u8(n, at) <= oldEnd)
                n[at] = char(u8(n, at) - 1);
        }
    }
    replace(std::move(next), classes);
}
void Scenarios::setRouteGroup(int key, int squadRow, int group, int pattern,
                              const ClassData &classes) {
    auto next = scenario(key);
    index(squadRow, next.squads.size(), "squad");
    const int prevGroup = LegionLayout::groupAt(next.layout, squadRow);
    const int prevPattern = LegionLayout::patternAt(next.layout, squadRow);
    if (group == prevGroup && (!group || pattern == prevPattern))
        return;
    if (group < 0 || group > 255 || (group && (pattern < 0 || pattern >= LegionLayout::patternCount)))
        throw Error("Choose a Legion group label (0 to 255) and formation pattern (0 to 8)");
    LegionLayout::setGroupAt(next.layout, squadRow, group, pattern);
    replace(std::move(next), classes);
}

void Scenarios::forkSquadRoute(int key, int squadRow, const ClassData &classes) {
    auto next = scenario(key);
    auto &e = next.layout;
    index(squadRow, e.deployments.size(), "squad");
    const int rawStart = u8(e.deployments[squadRow], 6);
    const bool dormant = rawStart >= 20;
    const int startId = dormant ? rawStart - 19 : rawStart;
    if (startId < 4 || startId >= 4 + e.nodes.size())
        return;
    const auto route = SquadRoute::read(next, squadRow, false);
    if (route.rows.isEmpty())
        return;
    if (e.nodes.size() + route.rows.size() > 16)
        throw Error(QString("Making a private copy needs %1 free node slot(s), but only %2 of 16 remain.")
                        .arg(route.rows.size())
                        .arg(16 - e.nodes.size()));
    QMap<int, int> remapId;
    const int baseRow = int(e.nodes.size());
    for (int i = 0; i < route.rows.size(); ++i)
        remapId[route.rows[i] + 4] = baseRow + i + 4;
    for (int i = 0; i < route.rows.size(); ++i) {
        QByteArray clone = e.nodes[route.rows[i]];
        const int newId = baseRow + i + 4;
        put8(clone, 0, quint8(newId));
        auto remapRef = [&](int at) {
            const int v = u8(clone, at);
            if (remapId.contains(v))
                put8(clone, at, quint8(remapId.value(v)));
            else if (v >= 20 && remapId.contains(v - 19))
                put8(clone, at, quint8(remapId.value(v - 19) + 19));
        };
        if (SquadRoute::isKind14Node(clone, &e)) {
            for (int at : {14, 15, 16, 17})
                remapRef(at);
        } else {
            if (u8(clone, 11) == 1 && !u8(clone, 13))
                remapRef(16);
            remapRef(17);
        }
        e.nodes << clone;
    }
    const int newStart = remapId.value(startId, startId);
    put8(e.deployments[squadRow], 6, quint8(dormant ? newStart + 19 : newStart));
    replace(std::move(next), classes);
}
} // namespace lordly
