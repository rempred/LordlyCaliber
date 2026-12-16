#include "engine/event_authoring.h"
#include "engine/item_data.h"
#include "engine/save_document.h"
#include "engine/scenarios.h"
#include "engine/scene_events.h"
#include "engine/scene_launch_plan.h"
#include "engine/scene_party.h"
#include "engine/squad_members.h"
#include "game/director/actor_body.h"
#include "game/director/actor_roster.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QSet>
#include <algorithm>
#include <functional>
namespace lordly {
namespace {
QVector<int> explicitRosterClasses(const DirectorProgram &program) {
    QVector<int> result;
    for (const auto &c : program.commands) {
        const auto &a = c.operands;
        if (c.opcode == 0x92 && a.size() == 2 && quint8(a[1]) > 0)
            result << int(quint8(a[1]));
        if ((c.opcode == 0x45 || c.opcode == 0xab) && a.size() == 2) {
            for (quint32 raw : a) {
                const qint32 signedVal = qint32(raw);
                if (signedVal > 0 && signedVal < 256)
                    result << int(signedVal);
            }
        }
    }
    return result;
}
int followJumpChain(const QByteArray &bytes, int target) {
    for (int hop = 0; hop < 4 && target >= 0 && target + 1 < bytes.size() && u8(bytes, target) == 1;
         ++hop)
        target = target + 2 + int(qint8(u8(bytes, target + 1))) * 2;
    return target;
}
} // namespace

bool SceneParty::EventHint::excludes(int cls) const {
    if (cls <= 0 || cls >= 256)
        return false;
    if (excludedClasses.contains(cls))
        return true;
    for (int ex : excludedClasses)
        if (ex > 0 && ex < 256 && lordly_roster_same(quint8(cls), quint8(ex)))
            return true;
    return false;
}

SceneParty::EventHint SceneParty::eventHint(const SceneEvents &events, const Directors &directors,
                                            const SceneLaunchPlan &plan,
                                            const Scenarios *scenarios) {
    EventHint hint;
    if (plan.steps.isEmpty())
        return hint;
    const int targetSelector = plan.steps.first().selector;
    int row = -1, requestOffset = -1, entryCursor = -1;
    if (!plan.site.isEmpty()) {
        try {
            const auto &s = SceneEvents::site(plan.site);
            row = s.row;
            requestOffset = s.offset;
            entryCursor = s.entryCursor;
        } catch (const Error &) {
            return hint;
        }
    } else if (plan.id.startsWith("event:")) {
        const auto parts = plan.id.split(':');
        if (parts.size() >= 3) {
            row = parts[1].toInt();
            requestOffset = parts[2].toInt();
        }
    }
    if (row < 0)
        return hint;

    int squadDeploymentId = -1;
    auto populateEncounterSquad = [&](int deploymentId) {
        if (!scenarios || deploymentId < 0 || !hint.encounterSquad.isEmpty())
            return;
        for (int skey : events.scenarioKeys(row)) {
            if (!scenarios->entries().contains(skey))
                continue;
            const auto &sc = scenarios->scenario(skey);
            const int count = qMin(sc.layout.deployments.size(), sc.squads.size());
            for (int i = 0; i < count; ++i) {
                if ((u8(sc.layout.deployments[i], 0) & 127) != deploymentId)
                    continue;
                const auto members = squadMembers(sc.squads[i]);
                if (members.isEmpty())
                    break;
                for (const auto &m : members)
                    hint.encounterSquad << EncounterMember{m.classId, m.cell, m.equipment};
                hint.encounterSource =
                    QString("%1 · deployment %2").arg(sc.name).arg(deploymentId);
                return;
            }
        }
    };

    // Check authored JSON event trees on this row for leader/character branches and squad triggers.
    const auto trees = events.flagEdits()[QString::number(row)].toObject()["trees"].toArray();
    for (const auto &tv : trees) {
        const auto tree = tv.toObject();
        const auto treeNodes = tree["nodes"].toArray();
        auto containsScene = [targetSelector](const QJsonArray &nodes) {
            return EventAuthoring::sceneReferences(nodes).values().contains(targetSelector);
        };
        const int group = tree["group"].toInt(-1);
        const int target = tree["target"].toInt(-1);
        if (squadDeploymentId < 0 && (group == 3 || group == 4) && target >= 30 &&
            containsScene(treeNodes))
            squadDeploymentId = target;
        std::function<void(const QJsonArray &)> walk = [&](const QJsonArray &nodes) {
            for (const auto &nv : nodes) {
                const auto o = nv.toObject();
                if (o["type"] == "if") {
                    const auto cond = o["condition"].toObject();
                    const auto ctype = cond["type"].toString();
                    const int cval = cond["value"].toInt(-1);
                    const int cmp = cond["comparison"].toInt(10);
                    if ((ctype == "leader" || ctype == "character") && cval > 0 && cval < 256 &&
                        (cmp == 10 || cmp == 11)) {
                        const bool inThen = containsScene(o["then"].toArray());
                        const bool inElse = containsScene(o["else"].toArray());
                        if (inThen && !inElse) {
                            if (cmp == 10) {
                                if (!hint.requiredClasses.contains(cval))
                                    hint.requiredClasses << cval;
                            } else {
                                hint.excludedClasses.insert(cval);
                            }
                        } else if (inElse && !inThen) {
                            if (cmp == 10) {
                                hint.excludedClasses.insert(cval);
                            } else if (!hint.requiredClasses.contains(cval)) {
                                hint.requiredClasses << cval;
                            }
                        }
                    }
                    walk(o["then"].toArray());
                    walk(o["else"].toArray());
                } else if (o["type"] == "choice") {
                    for (const auto &answer : o["branches"].toArray())
                        walk(answer.toObject()["nodes"].toArray());
                    walk(o["otherwise"].toArray());
                }
            }
        };
        walk(treeNodes);
    }

    if (requestOffset < 0 || row == 0 || row == 66 || row == 67 || row == 70 || row >= 110) {
        populateEncounterSquad(squadDeploymentId);
        return hint;
    }
    QByteArray bytes;
    try {
        bytes = events.program(row);
    } catch (const Error &) {
        return hint;
    }
    if (bytes.size() < 12 || u16(bytes, 0) == 2)
        return hint;

    QVector<QPair<int, int>> handlers;
    QVector<int> starts;
    for (int g = 0; g < 6; ++g) {
        const int tbl = u16(bytes, g * 2);
        if (tbl < 12 || tbl % 2 || tbl >= bytes.size())
            return hint;
        for (int at = tbl; at + 2 <= bytes.size(); at += 2) {
            const int entry = u16(bytes, at);
            if (entry == 0xffff)
                break;
            if (entry < 12 || entry % 2 || entry >= bytes.size())
                return hint;
            handlers << qMakePair(g, entry);
            if (!starts.contains(entry))
                starts << entry;
        }
    }
    std::sort(starts.begin(), starts.end());
    auto handlerEnd = [&](int st) {
        const int idx = int(starts.indexOf(st));
        return (idx >= 0 && idx + 1 < starts.size()) ? starts[idx + 1] : int(bytes.size());
    };
    int curEntry = entryCursor;
    if (!starts.contains(curEntry)) {
        curEntry = -1;
        for (int st : starts)
            if (st <= requestOffset)
                curEntry = st;
    }
    if (curEntry < 0)
        return hint;
    const int curEnd = handlerEnd(curEntry);
    auto guardSig = [&](int st) -> QPair<int, int> {
        if (st + 8 <= bytes.size() && u8(bytes, st) == 0x61 &&
            (u8(bytes, st + 1) == 0xf8 || u8(bytes, st + 1) == 0xfd) &&
            u8(bytes, st + 2) == 0x6a && u8(bytes, st + 4) == 0xa6 && u8(bytes, st + 5) == 0x01)
            return {int(u8(bytes, st + 1)), int(u8(bytes, st + 3))};
        return {-1, -1};
    };

    QSet<int> curGroups;
    for (const auto &[g, e] : handlers)
        if (e == curEntry)
            curGroups.insert(g);
    const auto curGuard = guardSig(curEntry);
    if (squadDeploymentId < 0 && curGuard.first == 0xfd && curGuard.second >= 0)
        squadDeploymentId = curGuard.second;
    populateEncounterSquad(squadDeploymentId);

    // 1. Earlier handlers in the same trigger group guarding the same town/squad.
    for (const auto &[g, e] : handlers) {
        if (!curGroups.contains(g))
            continue;
        if (e == curEntry)
            break;
        if (guardSig(e) != curGuard)
            continue;
        const int ee = handlerEnd(e);
        for (const auto &s2 : SceneEvents::sites()) {
            if (s2.row != row || s2.offset < e || s2.offset >= ee)
                continue;
            const int sel2 = events.target(s2.id);
            const quint32 key2 = directors.selectors().value(sel2);
            const auto res2 = directors.entries().constFind(key2);
            if (res2 != directors.entries().cend()) {
                for (int c : explicitRosterClasses(res2->program))
                    hint.excludedClasses.insert(c);
            }
        }
        for (int pc = e; pc + 4 < ee; pc += 2)
            if (u8(bytes, pc) == 0x6d && u8(bytes, pc + 4) == 0x03)
                hint.excludedClasses.insert(int(u8(bytes, pc + 1)));
    }

    // 2. Identity-family checks and direct leader-class checks preceding requestOffset.
    for (int pc = curEntry; pc + 4 < requestOffset && pc + 4 < curEnd; pc += 2) {
        if (u8(bytes, pc) == 0x6d && u8(bytes, pc + 4) == 0x03) {
            const int cls = int(u8(bytes, pc + 1));
            if (pc + 7 < curEnd && u8(bytes, pc + 6) == 0xbc) {
                const int tgt =
                    followJumpChain(bytes, pc + 8 + int(qint8(u8(bytes, pc + 7))) * 2);
                if (tgt > requestOffset ||
                    (tgt >= 0 && tgt < bytes.size() &&
                     (u8(bytes, tgt) == 0x2f || u8(bytes, tgt) == 0x11)))
                    hint.excludedClasses.insert(cls);
            } else if (pc + 19 < curEnd && u8(bytes, pc + 6) == 0xac &&
                       u8(bytes, pc + 12) == 0x03 && u8(bytes, pc + 14) == 0xbc &&
                       u8(bytes, pc + 16) == 0x68 && u8(bytes, pc + 18) == 0x02) {
                const int falseTgt =
                    followJumpChain(bytes, pc + 8 + int(qint8(u8(bytes, pc + 7))) * 2);
                const int rawTrue =
                    int(quint16(((pc + 20) / 2) + (int(u8(bytes, pc + 19)) << 8) +
                                u8(bytes, pc + 17))) *
                    2;
                const int trueTgt = followJumpChain(bytes, rawTrue);
                const bool trueExits =
                    trueTgt > requestOffset ||
                    (trueTgt >= 0 && trueTgt < bytes.size() &&
                     (u8(bytes, trueTgt) == 0x2f || u8(bytes, trueTgt) == 0x11));
                const bool falseExits =
                    falseTgt > requestOffset ||
                    (falseTgt >= 0 && falseTgt < bytes.size() &&
                     (u8(bytes, falseTgt) == 0x2f || u8(bytes, falseTgt) == 0x11));
                if (trueExits) {
                    hint.excludedClasses.insert(cls);
                } else if (trueTgt >= curEntry && trueTgt <= requestOffset && falseExits) {
                    bool straight = true;
                    for (int spc = trueTgt; spc < requestOffset; spc += 2) {
                        const quint8 sop = u8(bytes, spc);
                        if (sop == 0x11 || sop == 0x12 || sop == 0x02 ||
                            (sop == 0x2f &&
                             !(spc >= 2 && u8(bytes, spc - 2) == 0xa6 && u8(bytes, spc - 1) == 1))) {
                            straight = false;
                            break;
                        }
                    }
                    if (straight && !hint.requiredClasses.contains(cls))
                        hint.requiredClasses << cls;
                }
            }
        }
        if (pc + 7 < requestOffset && pc + 7 < curEnd && u8(bytes, pc) == 0x61 &&
            u8(bytes, pc + 1) == 0x08 && u8(bytes, pc + 2) == 0x62 &&
            (u8(bytes, pc + 3) == 0x21 || u8(bytes, pc + 3) == 0x19) &&
            u8(bytes, pc + 4) == 0x69 && u8(bytes, pc + 6) == 0xa6) {
            const int cls = int(u8(bytes, pc + 5));
            const int tgt = followJumpChain(bytes, pc + 8 + int(qint8(u8(bytes, pc + 7))) * 2);
            if (tgt > requestOffset) {
                hint.excludedClasses.insert(cls);
            } else if (tgt >= curEntry && tgt <= requestOffset) {
                bool straight = true;
                for (int spc = tgt; spc < requestOffset; spc += 2) {
                    const quint8 sop = u8(bytes, spc);
                    if (sop == 0x11 || sop == 0x12 || sop == 0x02 ||
                        (sop == 0x2f &&
                         !(spc >= 2 && u8(bytes, spc - 2) == 0xa6 && u8(bytes, spc - 1) == 1))) {
                        straight = false;
                        break;
                    }
                }
                if (straight && !hint.requiredClasses.contains(cls))
                    hint.requiredClasses << cls;
            }
        }
    }
    return hint;
}

std::optional<SceneParty> SceneParty::infer(const DirectorProgram &program, int classCount,
                                            const EventHint &hint) {
    SceneParty party;
    const int resource = program.resourceClass();
    party.preserved = resource == 2 || resource == 7;
    bool needed = party.preserved || resource == 8, hasRoster = false, usesSide1 = party.preserved,
         special = false;
    int binding = -1, reset = -1;
    auto valid = [=](quint32 c) { return c > 0 && c < quint32(classCount); };
    auto add = [&](int c) {
        if (!valid(c) || party.classes.size() == 5)
            return;
        for (int old : party.classes)
            if (lordly_roster_same(quint8(old), quint8(c)))
                return;
        party.classes << c;
    };
    QSet<int> bound;
    for (int i = 0; i < program.commands.size(); ++i) {
        const auto &c = program.commands[i];
        const auto &a = c.operands;
        if (c.opcode == 0x92 && a.size() == 2)
            add(quint8(a[1]));
        if ((c.opcode == 0x45 || c.opcode == 0xab) && a.size() == 2) {
            hasRoster = needed = true;
            if (qint32(a[0]) != 0)
                usesSide1 = true;
            add(qint32(a[0]));
            add(qint32(a[1]));
        }
        if (c.opcode == 0xa6) {
            usesSide1 = true;
            if (binding < 0)
                binding = i;
        }
        if (c.opcode == 0x95)
            usesSide1 = true;
        if (c.opcode == 0x96 && reset < 0)
            reset = i;
        needed |= c.opcode == 0xa6 || c.opcode == 0x3f || c.opcode == 0xa4;
        special |= c.opcode == 0xa9;
        if ((c.opcode == 0x14 || c.opcode == 0xa6 ||
             ((c.opcode == 0x92 || c.opcode == 0x95) && a.size() >= 2 && a[1] != 0)) &&
            !a.isEmpty())
            bound.insert(qint32(a[0]));
    }
    if (!needed)
        return {};
    for (int req : hint.requiredClasses)
        add(req);
    if ((party.classes.isEmpty() || !special) && !hint.excludes(81))
        add(81);
    if (!hint.excludes(2))
        add(2);
    for (int fallback : {4, 5, 13, 6, 7}) {
        if (!party.classes.isEmpty())
            break;
        if (!hint.excludes(fallback))
            add(fallback);
    }
    if (binding >= 0)
        for (int c : {4, 5, 13, 2, 4})
            if (party.classes.size() < 5 && valid(c) && !hint.excludes(c))
                party.classes << c;
    party.deployed = binding >= 0 && (reset < 0 || binding < reset);
    QMap<int, int> speakers, members;
    auto portrait = [](const DirectorCommand &c) {
        const auto face = c.operands[10];
        if (face < 165) return face;
        if (face >= 256 && face < 512) return face - 256;
        return quint32(0); // An explicit story face or automatic speaker cannot identify a class.
    };
    if (usesSide1 && !hint.encounterSquad.isEmpty()) {
        for (const auto &m : hint.encounterSquad) {
            if (valid(m.classId) && party.encounter.size() < 5) {
                party.encounter << m.classId;
                party.encounterSquad << m;
            }
        }
        if (!party.encounter.isEmpty()) {
            party.encounterSource = hint.encounterSource;
            party.leaderOnly = false;
        }
    }
    if (hasRoster && usesSide1 && party.encounter.isEmpty()) {
        for (const auto &c : program.commands)
            if (c.opcode == 0xbf && c.operands.size() >= 11) {
                const int slot = qint32(c.operands[3]);
                if (slot >= 1 && slot < 28 && !bound.contains(slot) && valid(portrait(c)) &&
                    !speakers.contains(slot))
                    speakers.insert(slot, portrait(c));
            }
        QSet<int> walked;
        for (const auto &c : program.commands)
            if (c.opcode == 0xa6 && c.operands.size() == 2 && c.operands[1] < 5) {
                const int member = c.operands[1];
                walked.insert(member);
                for (const auto &box : program.commands)
                    if (box.opcode == 0xbf && box.operands.size() >= 11 &&
                        box.operands[3] == c.operands[0] && valid(portrait(box))) {
                        if (!members.contains(member))
                            members.insert(member, portrait(box));
                        break;
                    }
            }
        auto values = speakers.values();
        for (int member = 0; member < 5 && !values.isEmpty(); ++member)
            if (!members.contains(member))
                members.insert(member, values.takeFirst());
        if (!members.isEmpty()) {
            int count = members.lastKey() + 1;
            for (int member : walked)
                count = qMax(count, member + 1);
            for (int member = 0; member < count; ++member)
                party.encounter << members.value(member, 2);
            party.leaderOnly = walked.isEmpty() && count == 1;
        }
    }
    return party;
}
QString SceneParty::description() const {
    auto names = [](const QVector<int> &ids) {
        QStringList values;
        for (int id : ids)
            values << QString::number(id);
        return values.join(", ");
    };
    auto text = QString("Sample party classes: %1. Class-default equipment and a sample formation.")
                    .arg(names(classes));
    if (!savedMembers.isEmpty())
        text = "Visiting unit from the selected save. Preview uses its members, formation, "
               "equipment, gender and alignment.";
    else
        text += " The sample visitor uses gender 0 and alignment 50.";
    if (!encounter.isEmpty()) {
        if (!encounterSource.isEmpty())
            text += QString(" Opposing squad from %1: %2.").arg(encounterSource, names(encounter));
        else
            text += QString(" Encounter classes inferred from dialogue: %1.").arg(names(encounter));
    }
    return text;
}
void SceneParty::useSavedUnit(const SaveDocument &save, int selected) {
    for (const auto &unit : save.units())
        if (unit.index == selected) {
            QVector<int> ids;
            QVector<SavedMember> members;
            for (int i = 0; i < unit.members.size(); ++i) {
                const int index = unit.members[i];
                if (!index || index == 255)
                    continue;
                const int cell = unit.cells[i];
                if (index >= 100 || cell < 0 || cell >= 9)
                    throw Error("Saved visiting unit has an invalid member or formation position");
                const auto record = save.memory().mid(0x193bc0 + 56 * index, 56);
                if (record.size() != 56 || !u8(record, 17))
                    throw Error("Saved visiting unit references an empty character");
                ids << u8(record, 17);
                members << SavedMember{index, cell, record};
            }
            if (ids.isEmpty())
                throw Error("Saved visiting unit has no members");
            classes = std::move(ids);
            savedMembers = std::move(members);
            return;
        }
    throw Error("Selected visiting unit is unavailable in the open save");
}
void SceneParty::supply(SceneActors &actors, const BodyAnimationData &data, bool reset,
                        const ItemData *items) const {
    ActorBindingInputs inputs;
    for (auto &row : inputs.rows)
        row = QByteArray(248, 0);
    QByteArray records;
    for (const auto &c : data.classes().entries())
        records += c.record;
    PresentationRoster roster;
    roster.sideGroups = {0, 30};
    int ordinal = 0;
    constexpr int formation[]{4, 1, 3, 5, 7};
    auto unit = [&](const QVector<int> &ids, bool side, int firstMember) {
        for (int member = 0; member < ids.size() && (!leaderOnly || member == 0); ++member) {
            if (ordinal == 20)
                throw Error("Preview party exceeds the native roster");
            const int primary = ids[member];
            const auto *saved =
                (&ids == &classes && !savedMembers.isEmpty()) ? &savedMembers.at(member) : nullptr;
            const auto *scenarioMember =
                (side && &ids == &encounter && member < encounterSquad.size())
                    ? &encounterSquad.at(member)
                    : nullptr;
            const int index = saved ? saved->index : firstMember + member;
            const int secondaryDefault = u8(data.classes().entries().at(primary).record, 69);
            const int secondary =
                saved ? u8(saved->record, 18) : (secondaryDefault ? secondaryDefault : primary);
            auto &row = inputs.rows[ordinal];
            put32(row, 0x40, (side ? 0x500 : 0) | (member == 0 ? 0x200 : 0));
            put32(row, 0x48, primary);
            put32(row, 0x4c, secondary);
            const int cell = saved
                                 ? saved->cell
                                 : (scenarioMember && scenarioMember->cell >= 0 &&
                                    scenarioMember->cell < 9)
                                       ? scenarioMember->cell
                                       : formation[member];
            const int lane = side ? cell % 3 : 2 - cell % 3,
                      depth = side ? cell / 3 : 8 - cell / 3;
            put32(row, 0x54, lane);
            put32(row, 0x58, depth);
            put8(row, 0xf6, index);
            put8(row, 0x34, saved ? u8(saved->record, 27) : 50);
            actors.supplyMemberGender(side, index, saved ? u8(saved->record, 20) : 0);
            uint16_t equipment[4];
            if (lordly_body_appearance(reinterpret_cast<const uint8_t *>(records.constData()),
                                       data.classes().entries().size(), primary, secondary,
                                       equipment))
                throw Error("Preview party has an invalid class appearance");
            if (scenarioMember && items) {
                const auto &itemEntries = items->entries();
                for (int eq : scenarioMember->equipment) {
                    if (eq <= 0 || eq >= itemEntries.size())
                        continue;
                    const int cat = u8(itemEntries[eq].record, ItemData::equipmentTypeOffset);
                    for (int s = 0; s < 4; ++s) {
                        const int def = equipment[s];
                        if (def > 0 && def < itemEntries.size() &&
                            u8(itemEntries[def].record, ItemData::equipmentTypeOffset) == cat) {
                            equipment[s] = uint16_t(eq);
                            break;
                        }
                    }
                }
            }
            for (int i = 0; i < 4; ++i)
                put16(row, 0x36 + i * 2, saved ? u16(saved->record, 42 + 2 * i) : equipment[i]);
            const bool paired = secondary == 10 || secondary == 25 || secondary == 123 ||
                                data.routes().entry(primary).construction == 2;
            const int children = secondary == 1 ? 3 : paired ? 2 : 1;
            for (int child = 0; child < children; ++child) {
                const quint32 address = 0x80400000U + quint32(ordinal * 3 + child) * 0x100;
                put32(row, child * 4, address);
                QByteArray object(0x30, 0);
                const int dx = children == 3 ? (child == 2 ? 9 : -9) * (side ? -1 : 1) : 0;
                const int dz = children == 3 ? (child == 0 ? -9 : child == 1 ? 9 : 0) : 0;
                put16(object, 0x28, quint16(38 * (depth - 4) + dx));
                put16(object, 0x2c, quint16(38 * (lane - 1) + dz));
                actors.supplyBodyObject(address, object);
            }
            roster.members[side ? 1 : 0].insert(index, {1, 0});
            if (side)
                inputs.unitMembers[member] = quint8(index);
            ++ordinal;
        }
    };
    // Encounter rows precede the current unit. With no encounter, reset appends
    // a deployed copy after existing rows, retaining their Actor row identities.
    if (!encounter.isEmpty())
        unit(encounter, true, 6);
    unit(classes, false, 1);
    if (encounter.isEmpty() && (deployed || reset))
        unit(classes, true, 1);
    actors.supplyBindingInputs(std::move(inputs));
    actors.supplyRosterLaunch({-3, 0, roster});
    actors.supplyPresentationLaunch({0, -3, roster});
}
} // namespace lordly
