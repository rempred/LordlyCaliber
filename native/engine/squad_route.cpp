#include "engine/squad_route.h"
#include <QSet>

namespace lordly {
namespace {
QString formatSite(int id, const QMap<int, QString> *sites) {
    if (sites && sites->contains(id))
        return QString("%1 (site %2)").arg(sites->value(id)).arg(id);
    return QString("site %1").arg(id);
}
QString formatSquad(int id, const QMap<int, QString> *squads) {
    if (squads && squads->contains(id))
        return squads->value(id);
    return QString("Squad %1").arg(id);
}
} // namespace

bool SquadRoute::extended(const QByteArray &n, const Eset *context) {
    if (u8(n, 11) > 3 || u8(n, 13) || u8(n, 14) || u8(n, 15))
        return true;
    const int condition = u8(n, 10) - 1;
    if (context && condition >= 0 && condition < context->conditions.size()) {
        const int kind = u8(context->conditions[condition], 1);
        // These predicates invoke mission-specific routing before the ordinary gate grammar.
        // Protect kind 20 conservatively outside its known key-54 special case too.
        if (kind == 14 || kind == 20)
            return true;
    }
    return false;
}
QVector<int> SquadRoute::targets(const QByteArray &n, const Eset *context) {
    // A zero fallback disables the whole native resolver, including branch A.
    if (!u8(n, 17))
        return {};
    if (extended(n, context))
        return {u8(n, 17)};
    if (u8(n, 11) == 1)
        return {u8(n, 16), u8(n, 17)};
    return {u8(n, 17)};
}
SquadRoute SquadRoute::read(const Scenario &s, int squad) {
    SquadRoute out;
    const auto &e = s.layout;
    if (squad < 0 || squad >= e.deployments.size())
        return out;
    auto leader = [&](int row) {
        if (row > 1 && u8(e.deployments[row - 1], 16))
            while (row > 1 && e.deployments[row - 1][16] == e.deployments[row - 2][16])
                --row;
        return row;
    };
    out.leader = leader(squad);
    auto resolveStart = [](int code) { return code >= 20 ? code - 19 : code; };
    auto traverse = [&](int start) {
        QVector<int> rows;
        QList<int> pending{resolveStart(start)};
        while (!pending.isEmpty()) {
            const int target = resolveStart(pending.takeFirst());
            const int row = target - 4;
            if (row < 0 || row >= e.nodes.size() || rows.contains(row))
                continue;
            rows << row;
            const auto next = targets(e.nodes[row], &e);
            for (auto it = next.crbegin(); it != next.crend(); ++it)
                pending.prepend(*it);
        }
        return rows;
    };
    out.rows = traverse(u8(e.deployments[out.leader], 6));
    QSet<int> shared;
    for (int i = 0; i < e.deployments.size(); ++i) {
        if (leader(i) == out.leader)
            continue;
        for (int row : traverse(u8(e.deployments[leader(i)], 6)))
            shared.insert(row);
    }
    // Also protect entry points from currently unassigned native scripts.
    for (int i = 0; i < e.nodes.size(); ++i) {
        if (out.rows.contains(i))
            continue;
        auto ids = targets(e.nodes[i], &e);
        if (extended(e.nodes[i], &e))
            for (int at : {14, 15, 16})
                ids << u8(e.nodes[i], at);
        for (int id : ids)
            for (int row : traverse(id))
                shared.insert(row);
    }
    for (int row : out.rows)
        if (shared.contains(row))
            out.sharedRows << row;
    return out;
}

int SquadRoute::action(const QByteArray &n) {
    const int kind = u8(n, 1), move = u8(n, 2), wait = u8(n, 3);
    if (kind == 2)
        return int(SquadBehavior::WaitDormant);
    if (kind == 0 && move == 0) {
        if (wait == 0)
            return int(SquadBehavior::Guard);
        if (wait == 1)
            return int(SquadBehavior::Intercept);
        if (wait == 2)
            return int(SquadBehavior::GuardAndFace);
        return -1;
    }
    if (kind != 1)
        return -1;
    if (move == 0 && wait == 0)
        return int(SquadBehavior::Move);
    if (move == 0 && wait == 1)
        return int(SquadBehavior::MoveAndAttack);
    if (move == 0 && wait == 2)
        return int(SquadBehavior::Retreat);
    if (move == 1 && wait == 0)
        return int(SquadBehavior::AdvanceAndGuard);
    if (move == 1 && wait == 1)
        return int(SquadBehavior::HitAndRun);
    if (move == 1 && wait == 2)
        return int(SquadBehavior::AdvanceAndDefend);
    if (move == 2 && wait == 0)
        return int(SquadBehavior::Evade);
    if (move == 2 && wait == 1)
        return int(SquadBehavior::EvadeAndIntercept);
    if (move == 2 && wait == 2)
        return int(SquadBehavior::EvadeAndDefend);
    return -1;
}

bool SquadRoute::encodeAction(int act, quint8 &kind, quint8 &move, quint8 &wait) {
    switch (act) {
    case int(SquadBehavior::Guard):
        kind = 0; move = 0; wait = 0; return true;
    case int(SquadBehavior::Intercept):
        kind = 0; move = 0; wait = 1; return true;
    case int(SquadBehavior::GuardAndFace):
        kind = 0; move = 0; wait = 2; return true;
    case int(SquadBehavior::Move):
        kind = 1; move = 0; wait = 0; return true;
    case int(SquadBehavior::MoveAndAttack):
        kind = 1; move = 0; wait = 1; return true;
    case int(SquadBehavior::Retreat):
        kind = 1; move = 0; wait = 2; return true;
    case int(SquadBehavior::AdvanceAndGuard):
        kind = 1; move = 1; wait = 0; return true;
    case int(SquadBehavior::HitAndRun):
        kind = 1; move = 1; wait = 1; return true;
    case int(SquadBehavior::AdvanceAndDefend):
        kind = 1; move = 1; wait = 2; return true;
    case int(SquadBehavior::Evade):
        kind = 1; move = 2; wait = 0; return true;
    case int(SquadBehavior::EvadeAndIntercept):
        kind = 1; move = 2; wait = 1; return true;
    case int(SquadBehavior::EvadeAndDefend):
        kind = 1; move = 2; wait = 2; return true;
    case int(SquadBehavior::WaitDormant):
        kind = 2; move = 0; wait = 0; return true;
    default:
        return false;
    }
}

QString SquadRoute::actionLabel(int act) {
    switch (act) {
    case int(SquadBehavior::Guard):
        return "Guard post (hold still)";
    case int(SquadBehavior::Intercept):
        return "Guard post & intercept nearby";
    case int(SquadBehavior::GuardAndFace):
        return "Defend post & face enemies";
    case int(SquadBehavior::Move):
        return "March direct, then guard";
    case int(SquadBehavior::MoveAndAttack):
        return "March direct, then intercept";
    case int(SquadBehavior::Retreat):
        return "March direct, then defend & face";
    case int(SquadBehavior::AdvanceAndGuard):
        return "Advance & engage, then guard";
    case int(SquadBehavior::HitAndRun):
        return "Advance & engage, then intercept";
    case int(SquadBehavior::AdvanceAndDefend):
        return "Advance & engage, then defend & face";
    case int(SquadBehavior::Evade):
        return "Evade enemies, then guard";
    case int(SquadBehavior::EvadeAndIntercept):
        return "Evade enemies, then intercept";
    case int(SquadBehavior::EvadeAndDefend):
        return "Evade enemies, then defend & face";
    case int(SquadBehavior::WaitDormant):
        return "Stay dormant until triggered";
    default:
        return "Preserved action (Advanced)";
    }
}

QString SquadRoute::actionDescription(int act) {
    switch (act) {
    case int(SquadBehavior::Guard):
        return "Holds its position without chasing nearby enemies. Battles still occur on contact.";
    case int(SquadBehavior::Intercept):
        return "Waits at its position and pursues enemies that come within intercept range.";
    case int(SquadBehavior::GuardAndFace):
        return "Anchors its post and turns to face approaching enemies without leaving its spot.";
    case int(SquadBehavior::Move):
        return "Marches directly to the destination (ignoring side targets), then holds still.";
    case int(SquadBehavior::MoveAndAttack):
        return "Marches directly to the destination, then intercepts nearby enemies on arrival.";
    case int(SquadBehavior::Retreat):
        return "Marches directly to the destination, then anchors and faces approaching enemies on arrival.";
    case int(SquadBehavior::AdvanceAndGuard):
        return "Advances toward the destination while diverting to engage enemies in range, then holds still on arrival.";
    case int(SquadBehavior::HitAndRun):
        return "Advances toward the destination while engaging enemies in range, then intercepts nearby enemies on arrival.";
    case int(SquadBehavior::AdvanceAndDefend):
        return "Advances toward the destination while engaging enemies in range, then defends and faces enemies on arrival.";
    case int(SquadBehavior::Evade):
        return "Moves toward the destination while actively steering away from enemies, then holds still on arrival.";
    case int(SquadBehavior::EvadeAndIntercept):
        return "Moves toward the destination while steering away from enemies, then intercepts nearby enemies on arrival.";
    case int(SquadBehavior::EvadeAndDefend):
        return "Moves toward the destination while steering away from enemies, then defends and faces enemies on arrival.";
    case int(SquadBehavior::WaitDormant):
        return "Remains inactive and does not move until its trigger condition activates the next step.";
    default:
        return "Uses a preserved native movement/wait byte combination.";
    }
}

QString SquadRoute::actionName(const QByteArray &n) {
    return actionLabel(action(n));
}

QString SquadRoute::builtinNodeName(int id, const Eset *context) {
    if (id == 0)
        return "Stay on this step";
    if (id == 1)
        return "Guard post (hold still)";
    if (id == 2)
        return "Defend post & face enemies";
    if (id == 3)
        return "Guard post & intercept nearby";
    if (id == 255)
        return "Withdraw squad from field";
    if (id >= 20) {
        const int target = id - 19;
        QString inner;
        if (target >= 1 && target <= 3)
            inner = builtinNodeName(target, context);
        else if (context && target >= 4 && target < 4 + context->nodes.size())
            inner = QString("Node %1 (%2)").arg(target).arg(actionName(context->nodes[target - 4]));
        else
            inner = QString("order %1").arg(target);
        return QString("Dormant until <15 active enemies, then %1").arg(inner);
    }
    if (context && id >= 4 && id < 4 + context->nodes.size())
        return QString("Node %1 (%2)").arg(id).arg(actionName(context->nodes[id - 4]));
    return QString("Unresolved order %1 (preserved)").arg(id);
}

QString SquadRoute::retreatPolicyName(int policy) {
    switch (policy) {
    case 1:
        return "Cautious (retreat <75% HP / >75 fatigue)";
    case 2:
        return "Balanced (retreat <50% HP / >75 fatigue)";
    case 3:
        return "Aggressive (retreat <25% HP only)";
    case 4:
        return "Hold to the end (never retreat)";
    default:
        return QString("Original policy (%1)").arg(policy);
    }
}

QString SquadRoute::retreatPolicyDescription(int policy) {
    switch (policy) {
    case 1:
        return "Uses healing supplies below 35% HP; retreats to a friendly stronghold below 75% HP or above 75 fatigue.";
    case 2:
        return "Uses healing supplies below 25% HP; retreats to a friendly stronghold below 50% HP or above 75 fatigue.";
    case 3:
        return "Uses healing supplies below 25% HP; retreats to a friendly stronghold only below 25% HP (ignores fatigue).";
    case 4:
        return "Uses healing supplies below 25% HP; never leaves its orders to retreat to a stronghold.";
    default:
        return "Preserved native retreat/auto-heal threshold value.";
    }
}

bool SquadRoute::isEditableConditionKind(int kind) {
    switch (kind) {
    case 1: case 2: case 3: case 4: case 5: case 6: case 7: case 8:
    case 9: case 10: case 11: case 12: case 13: case 15: case 16:
    case 19: case 21: case 22: case 23: case 24: case 25: case 26: case 27:
        return true;
    default:
        return false;
    }
}

bool SquadRoute::isAreaConditionKind(int kind) {
    return kind == 1 || kind == 2 || kind == 5 || kind == 8 || kind == 16 || kind == 23;
}

bool SquadRoute::isSquadConditionKind(int kind) {
    return kind == 5 || kind == 8 || kind == 10 || kind == 19 || kind == 23;
}

bool SquadRoute::isSiteConditionKind(int kind) {
    return kind == 3 || kind == 4 || kind == 7 || kind == 11 || kind == 12 || kind == 27;
}

int SquadRoute::stageFlagForSelector(int selector) {
    if (selector == 1)
        return 0;
    if (selector >= 6 && selector <= 18)
        return selector - 5;
    if (selector == 23)
        return 14;
    return -1;
}

int SquadRoute::selectorForStageFlag(int flag) {
    if (flag == 0)
        return 1;
    if (flag >= 1 && flag <= 13)
        return flag + 5;
    if (flag == 14)
        return 23;
    return 1;
}

QString SquadRoute::conditionKindName(int kind) {
    switch (kind) {
    case 0:  return "Deleted slot (reusable)";
    case 1:  return "Player or ally enters area (latches)";
    case 2:  return "No enemy squad inside area (latches)";
    case 3:  return "No enemy squad near site (latches)";
    case 4:  return "Player squad occupies town / stronghold (latches)";
    case 5:  return "Watched squad is inside area (live)";
    case 6:  return "Stage event flag is ON (latches)";
    case 7:  return "Player or ally is near site (latches)";
    case 8:  return "Watched squad enters area (latches)";
    case 9:  return "Active scenario squads at most… (consumes)";
    case 10: return "Watched squad defeated or fought a battle (latches)";
    case 11: return "Enemy squad (not Squad 30) occupies site (latches)";
    case 12: return "Town / stronghold is enemy-controlled (live)";
    case 13: return "Player occupies either of two sites (latches)";
    case 14: return "4-way site & low-enemy branch (scripted)";
    case 15: return "Player occupies any listed site (latches)";
    case 16: return "This squad is inside an area (live)";
    case 17: return "Unused empty trigger slot (kind 17)";
    case 18: return "Unused empty trigger slot (kind 18)";
    case 19: return "Watched squad defeated or leader KO'd (latches)";
    case 20: return "Stage flag cycle (mission 54 script)";
    case 21: return "This squad fought a battle (consumes)";
    case 22: return "Mission clock reaches hour (while stopped)";
    case 23: return "Watched squad is inside area (direct live)";
    case 24: return "This squad reached its final destination (live)";
    case 25: return "This squad is at full HP and 0 fatigue (live)";
    case 26: return "Any allied scenario squad fought a battle (consumes)";
    case 27: return "This squad stopped at site (live)";
    default: return QString("Original event (kind %1)").arg(kind);
    }
}

QString SquadRoute::conditionDescription(int kind) {
    switch (kind) {
    case 0:
        return "Tombstoned slot kept to preserve higher condition IDs. Adding a new condition recycles it automatically.";
    case 1:
        return "Triggers once any active player or allied squad enters the highlighted area (0..255 coordinates). Stays ON permanently for the rest of the mission.";
    case 2:
        return "Triggers once no enemy squad is inside the highlighted area. Stays ON permanently once triggered.";
    case 3:
        return "Triggers once no enemy squad is within proximity of the selected town or stronghold. Stays ON permanently.";
    case 4:
        return "Triggers once any active player or allied squad occupies this liberated town or stronghold (or enters it on castle/assault stages). Stays ON permanently.";
    case 5:
        return "True while the watched scenario squad is active and inside the highlighted area (edges included). Re-evaluated periodically.";
    case 6:
        return "Triggers once the selected in-mission stage event flag (set by scenario scripts) turns ON. Stays ON permanently.";
    case 7:
        return "Triggers once any active player or allied squad approaches near the selected site. Stays ON permanently.";
    case 8:
        return "Triggers once the watched scenario squad enters the highlighted area. Stays ON permanently for the rest of the mission.";
    case 9:
        return "True while 1 to N normal scenario squads remain active (never true at 0; excludes your army). Each successful read consumes the flag until the next periodic scan.";
    case 10:
        return "Triggers once the watched scenario squad is defeated/removed OR engages in a battle. Stays ON permanently (most common reinforcement trigger in retail).";
    case 11:
        return "Triggers once any active enemy squad other than Squad 30 occupies the selected site. Requires Bugfix 5.4 in vanilla ROMs.";
    case 12:
        return "True while this town or stronghold is currently enemy-controlled. Re-evaluated periodically and turns OFF once liberated.";
    case 13:
        return "Triggers once any active player or allied squad occupies either Site A (byte 6) or Site B (byte 7). Stays ON permanently.";
    case 14:
        return "Special 4-way mission script checking player occupation of sites 1/2/3/6 while fewer than 7 enemies remain active.";
    case 15:
        return "Triggers once any active player or allied squad occupies any of the site IDs listed in bytes 6..9. Requires Bugfix 5.4 in vanilla ROMs.";
    case 16:
        return "True while this squad itself is inside the highlighted area (edges included). Checked live on every order evaluation.";
    case 19:
        return "Triggers once the watched scenario squad is defeated/removed OR its leader is knocked out. Stays ON permanently.";
    case 20:
        return "Special mission 54 stage-flag cycle script preserved intact.";
    case 21:
        return "Triggers immediately after this squad completes a battle. Consumed once read so it fires once per battle.";
    case 22:
        return "True when the mission clock hour equals the target hour (0..23) and this squad is currently stopped.";
    case 23:
        return "True right now while the watched scenario squad is inside the highlighted area (checked directly without waiting for a periodic scan).";
    case 24:
        return "True once this squad finishes traveling through all waypoints on this step and stops.";
    case 25:
        return "True when this squad is at 100% HP and 0 fatigue (for example, after resting at a stronghold).";
    case 26:
        return "Triggers when any allied scenario squad engages in a battle. Consumed once read.";
    case 27:
        return "True while this squad is stopped at the selected town or stronghold.";
    default:
        return "Preserved native mission event condition.";
    }
}

QString SquadRoute::conditionName(const Eset &e, int id, const QMap<int, QString> *sites,
                                  const QMap<int, QString> *squads) {
    if (!id)
        return "No extra condition";
    if (id < 1 || id > e.conditions.size())
        return QString("Unresolved condition %1").arg(id);
    const auto &c = e.conditions[id - 1];
    const int kind = u8(c, 1);
    const int b2 = u8(c, 2), b3 = u8(c, 3), b4 = u8(c, 4), b5 = u8(c, 5), b6 = u8(c, 6);
    QString name;
    switch (kind) {
    case 0:
        name = "Deleted slot (reusable)";
        break;
    case 1:
        name = QString("Player or ally enters area (%1, %2) to (%3, %4) (latches)")
                   .arg(b2).arg(b3).arg(b4).arg(b5);
        break;
    case 2:
        name = QString("No enemy squad in area (%1, %2) to (%3, %4) (latches)")
                   .arg(b2).arg(b3).arg(b4).arg(b5);
        break;
    case 3:
        name = QString("No enemy squad near %1 (latches)").arg(formatSite(b6, sites));
        break;
    case 4:
        name = QString("Player occupies %1 (latches)").arg(formatSite(b6, sites));
        break;
    case 5:
        name = QString("%1 is in area (%2, %3) to (%4, %5) (live)")
                   .arg(formatSquad(b6, squads)).arg(b2).arg(b3).arg(b4).arg(b5);
        break;
    case 6: {
        const int flag = stageFlagForSelector(b6);
        name = flag >= 0
                   ? QString("Stage event flag %1 is ON (latches)").arg(flag)
                   : QString("Stage event selector %1 (invalid in retail)").arg(b6);
        break;
    }
    case 7:
        name = QString("Player or ally near %1 (latches)").arg(formatSite(b6, sites));
        break;
    case 8:
        name = QString("%1 enters area (%2, %3) to (%4, %5) (latches)")
                   .arg(formatSquad(b6, squads)).arg(b2).arg(b3).arg(b4).arg(b5);
        break;
    case 9:
        name = QString("Active scenario squads at most %1 (consumes)").arg(b6);
        break;
    case 10:
        name = QString("%1 defeated or fought a battle (latches)").arg(formatSquad(b6, squads));
        break;
    case 11:
        name = QString("Enemy (not Squad 30) occupies %1 (latches)").arg(formatSite(b6, sites));
        break;
    case 12:
        name = QString("%1 is enemy-controlled (live)").arg(formatSite(b6, sites));
        break;
    case 13:
        name = QString("Player occupies %1 or %2 (latches)")
                   .arg(formatSite(b6, sites), formatSite(u8(c, 7), sites));
        break;
    case 14:
        name = "Player occupies site 1/2/3/6 with <7 active enemies (4-way script)";
        break;
    case 15: {
        QStringList listed;
        for (int at = 6; at <= 9; ++at)
            if (u8(c, at))
                listed << formatSite(u8(c, at), sites);
        name = QString("Player occupies any of [%1] (latches)")
                   .arg(listed.isEmpty() ? QString("none") : listed.join(", "));
        break;
    }
    case 16:
        name = QString("This squad is in area (%1, %2) to (%3, %4) (live)")
                   .arg(b2).arg(b3).arg(b4).arg(b5);
        break;
    case 17:
    case 18:
        name = QString("Unused empty trigger slot (kind %1)").arg(kind);
        break;
    case 19:
        name = QString("%1 defeated or leader KO'd (latches)").arg(formatSquad(b6, squads));
        break;
    case 20:
        name = "Stage flag cycle (mission 54 script)";
        break;
    case 21:
        name = "This squad fought a battle (consumes)";
        break;
    case 22:
        name = QString("Mission clock reaches %1:00 while stopped (live)").arg(b6, 2, 10, QChar('0'));
        break;
    case 23:
        name = QString("%1 is in area (%2, %3) to (%4, %5) (direct live)")
                   .arg(formatSquad(b6, squads)).arg(b2).arg(b3).arg(b4).arg(b5);
        break;
    case 24:
        name = "This squad reached its final destination (live)";
        break;
    case 25:
        name = "This squad is at full HP and 0 fatigue (live)";
        break;
    case 26:
        name = "Any allied scenario squad fought a battle (consumes)";
        break;
    case 27:
        name = QString("This squad stopped at %1 (live)").arg(formatSite(b6, sites));
        break;
    default:
        name = QString("Original event (kind %1)").arg(kind);
        break;
    }
    return QString("%1 · %2").arg(id).arg(name);
}
} // namespace lordly
