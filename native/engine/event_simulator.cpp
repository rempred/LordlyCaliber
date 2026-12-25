#include "engine/event_simulator.h"
#include "engine/event_authoring.h"
#include "engine/event_flag_links.h"
#include "engine/event_script.h"
#include "engine/retail_event_gate.h"
#include "engine/scenario_resources.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <algorithm>
#include <cmath>

namespace lordly {

void EventSimulationState::setConsumable(int itemId, int owned, int assigned) {
    if (itemId <= 0) return;
    const int cap = std::clamp(consumableBagCapacity, 40, 254);
    for (int i = 0; i < cap; ++i) {
        auto &slot = consumables[i];
        if (slot.itemId == quint16(itemId)) {
            slot.owned = quint8(std::clamp(owned, 0, 99));
            slot.assigned = quint8(std::clamp(assigned, 0, int(slot.owned)));
            if (slot.owned == 0) slot.itemId = 0;
            return;
        }
    }
    if (owned <= 0) return;
    for (int i = 0; i < cap; ++i) {
        auto &slot = consumables[i];
        if (slot.itemId == 0) {
            slot.itemId = quint16(itemId);
            slot.owned = quint8(std::clamp(owned, 0, 99));
            slot.assigned = quint8(std::clamp(assigned, 0, int(slot.owned)));
            return;
        }
    }
}

void EventSimulationState::setEquipment(int itemId, int owned, int assigned) {
    if (itemId <= 0) return;
    for (auto &slot : equipment) {
        if (slot.itemId == quint16(itemId)) {
            slot.owned = quint8(std::clamp(owned, 0, 99));
            slot.assigned = quint8(std::clamp(assigned, 0, int(slot.owned)));
            if (slot.owned == 0) slot.itemId = 0;
            return;
        }
    }
    if (owned <= 0) return;
    for (auto &slot : equipment) {
        if (slot.itemId == 0) {
            slot.itemId = quint16(itemId);
            slot.owned = quint8(std::clamp(owned, 0, 99));
            slot.assigned = quint8(std::clamp(assigned, 0, int(slot.owned)));
            return;
        }
    }
}

int EventSimulationState::consumableOwned(int itemId) const {
    const int cap = std::clamp(consumableBagCapacity, 40, 254);
    for (int i = 0; i < cap; ++i)
        if (consumables[i].itemId == quint16(itemId)) return consumables[i].owned;
    return 0;
}

int EventSimulationState::equipmentOwned(int itemId) const {
    for (const auto &slot : equipment)
        if (slot.itemId == quint16(itemId)) return slot.owned;
    return 0;
}

EventSimulationState EventSimulationState::fromJson(const QJsonObject &obj) {
    EventSimulationState s;
    if (obj.contains("flags") && obj["flags"].isObject()) {
        const auto f = obj["flags"].toObject();
        for (auto it = f.cbegin(); it != f.cend(); ++it) {
            bool ok = false;
            const int id = it.key().toInt(&ok);
            if (ok && id >= 0 && id < 768)
                s.flags[id] = it.value().isBool() ? it.value().toBool() : (it.value().toInt() != 0);
        }
    }
    if (obj.contains("transientFlags") && obj["transientFlags"].isObject()) {
        const auto f = obj["transientFlags"].toObject();
        for (auto it = f.cbegin(); it != f.cend(); ++it) {
            bool ok = false;
            const int id = it.key().toInt(&ok);
            if (ok && id >= 0 && id < 256)
                s.transientFlags[id] = it.value().isBool() ? it.value().toBool() : (it.value().toInt() != 0);
        }
    }
    if (obj.contains("chaos")) s.chaosFrame = std::clamp(obj["chaos"].toInt(50), 0, 100);
    if (obj.contains("chaosFrame")) s.chaosFrame = std::clamp(obj["chaosFrame"].toInt(50), 0, 100);
    if (obj.contains("goth")) s.goth = quint32(std::max(0, obj["goth"].toInt(10000)));
    if (obj.contains("year")) s.calendarYear = obj["year"].toInt(251);
    if (obj.contains("month")) s.calendarMonth = obj["month"].toInt(3);
    if (obj.contains("day")) s.calendarDay = obj["day"].toInt(3);
    if (obj.contains("rngSeed")) s.rngSeed = quint32(obj["rngSeed"].toInt(1));
    if (obj.contains("targetTown")) s.targetTown = obj["targetTown"].toInt(1);
    if (obj.contains("targetSquad")) s.targetSquad = obj["targetSquad"].toInt(0);
    if (obj.contains("sourceSquad")) s.sourceSquad = obj["sourceSquad"].toInt(0);
    if (obj.contains("defaultAnswer")) s.defaultAnswer = obj["defaultAnswer"].toInt(1);
    if (obj.contains("answers") && obj["answers"].isArray()) {
        for (const auto &v : obj["answers"].toArray()) s.answerQueue << v.toInt(1);
    }
    if (obj.contains("sceneAnswers") && obj["sceneAnswers"].isObject()) {
        const auto sa = obj["sceneAnswers"].toObject();
        for (auto it = sa.cbegin(); it != sa.cend(); ++it) {
            bool ok = false;
            const int sel = it.key().toInt(&ok);
            if (ok) s.sceneAnswers[sel] = it.value().toInt(1);
        }
    }
    if (obj.contains("squadStates") && obj["squadStates"].isObject()) {
        const auto ss = obj["squadStates"].toObject();
        for (auto it = ss.cbegin(); it != ss.cend(); ++it) {
            bool ok = false;
            const int sq = it.key().toInt(&ok);
            if (ok) s.squadStates[sq] = it.value().toInt();
        }
    }
    if (obj.contains("squadMembers") && obj["squadMembers"].isObject()) {
        const auto sm = obj["squadMembers"].toObject();
        for (auto it = sm.cbegin(); it != sm.cend(); ++it) {
            bool ok = false;
            const int sq = it.key().toInt(&ok);
            if (!ok || !it.value().isArray()) continue;
            std::array<quint8, 5> members{};
            const auto arr = it.value().toArray();
            for (int k = 0; k < 5 && k < arr.size(); ++k)
                members[k] = quint8(arr[k].toInt(0));
            s.squadMembers[sq] = members;
        }
    }
    if (obj.contains("worldRoads") && obj["worldRoads"].isObject()) {
        const auto wr = obj["worldRoads"].toObject();
        for (auto it = wr.cbegin(); it != wr.cend(); ++it) {
            bool ok = false;
            const int rd = it.key().toInt(&ok);
            if (ok) s.worldRoads[rd] = it.value().isBool() ? it.value().toBool() : (it.value().toInt() != 0);
        }
    }
    if (obj.contains("townOwners") && obj["townOwners"].isObject()) {
        const auto to = obj["townOwners"].toObject();
        for (auto it = to.cbegin(); it != to.cend(); ++it) {
            bool ok = false;
            const int t = it.key().toInt(&ok);
            if (!ok) continue;
            if (it.value().isString()) {
                const auto owner = it.value().toString();
                s.townOwners[t - 1] = owner == "player" ? 2 : owner == "enemy" ? 4 : 0;
            } else {
                s.townOwners[t - 1] = it.value().toInt();
            }
        }
    }
    if (obj.contains("consumables") && obj["consumables"].isObject()) {
        const auto c = obj["consumables"].toObject();
        for (auto it = c.cbegin(); it != c.cend(); ++it) {
            bool ok = false;
            const int id = it.key().toInt(&ok);
            if (ok) s.setConsumable(id, it.value().toInt());
        }
    }
    if (obj.contains("equipment") && obj["equipment"].isObject()) {
        const auto e = obj["equipment"].toObject();
        for (auto it = e.cbegin(); it != e.cend(); ++it) {
            bool ok = false;
            const int id = it.key().toInt(&ok);
            if (ok) s.setEquipment(id, it.value().toInt());
        }
    }
    if (obj.contains("army") && obj["army"].isArray()) {
        int autoSlot = 0;
        for (const auto &v : obj["army"].toArray()) {
            const auto ch = v.toObject();
            SimRosterCharacter entry;
            entry.slot = ch.contains("slot") ? ch["slot"].toInt(autoSlot) : autoSlot;
            entry.primaryId = quint16(ch["character"].toInt(ch["primaryId"].toInt(0)));
            entry.secondaryClass = quint16(ch["class"].toInt(entry.primaryId));
            entry.hp = quint16(ch["hp"].toInt(100));
            entry.status = quint8(ch["status"].toInt(0));
            entry.alignment = quint8(ch["alignment"].toInt(50));
            s.armyRoster << entry;
            ++autoSlot;
        }
    }
    if (obj.contains("maxSteps")) s.maxSteps = std::clamp(obj["maxSteps"].toInt(4096), 32, 65536);
    return s;
}

QJsonObject EventSimulationResult::toJson() const {
    QJsonObject out;
    out["status"] = status;
    out["row"] = row;
    if (group >= 0) out["group"] = group;
    if (location >= 0) out["location"] = location;
    out["totalSteps"] = totalSteps;

    QJsonArray hArr;
    for (const auto &h : handlers) {
        QJsonObject ho;
        ho["entry"] = h.entry;
        if (h.group >= 0) ho["group"] = h.group;
        if (h.ruleIndex >= 0) ho["ruleIndex"] = h.ruleIndex;
        if (!h.authoredId.isEmpty()) ho["authoredId"] = h.authoredId;
        if (!h.title.isEmpty()) ho["title"] = h.title;
        ho["matched"] = h.matched;
        ho["stoppedDispatch"] = h.stoppedDispatch;
        ho["stepsExecuted"] = h.stepsExecuted;
        if (!h.skipReason.isEmpty()) ho["skipReason"] = h.skipReason;
        hArr.append(ho);
    }
    out["handlers"] = hArr;

    QJsonArray scenesArr;
    for (const auto &sc : scenesPlayed) {
        QJsonObject so;
        so["selector"] = sc.selector;
        so["offset"] = sc.offset;
        if (sc.rewardToken) so["rewardToken"] = int(*sc.rewardToken);
        scenesArr.append(so);
    }
    out["scenesPlayed"] = scenesArr;

    QJsonObject fChanges;
    for (auto it = flagChanges.cbegin(); it != flagChanges.cend(); ++it)
        fChanges[QString::number(it.key())] = it.value();
    out["flagChanges"] = fChanges;

    if (!transientFlagChanges.isEmpty()) {
        QJsonObject tf;
        for (auto it = transientFlagChanges.cbegin(); it != transientFlagChanges.cend(); ++it)
            tf[QString::number(it.key())] = it.value();
        out["transientFlagChanges"] = tf;
    }

    QJsonArray itemsArr;
    for (const auto &ic : itemChanges) {
        itemsArr.append(QJsonObject{
            {"inventory", ic.inventory}, {"item", ic.itemId},
            {"delta", ic.delta}, {"newCount", ic.newCount}});
    }
    out["itemChanges"] = itemsArr;

    QJsonArray recArr;
    for (const auto &r : recruits)
        recArr.append(QJsonObject{{"template", r.templateId}, {"mode", r.mode}});
    out["recruits"] = recArr;

    if (gothDelta != 0) out["gothDelta"] = double(gothDelta);
    if (daysDelta != 0) out["daysDelta"] = daysDelta;
    if (chaosAfter != chaosBefore) {
        out["chaosBefore"] = chaosBefore;
        out["chaosAfter"] = chaosAfter;
    }
    if (!worldRoadChanges.isEmpty()) {
        QJsonObject wr;
        for (auto it = worldRoadChanges.cbegin(); it != worldRoadChanges.cend(); ++it)
            wr[QString::number(it.key())] = it.value();
        out["worldRoadChanges"] = wr;
    }
    if (!worldLocationChanges.isEmpty()) {
        QJsonObject wl;
        for (auto it = worldLocationChanges.cbegin(); it != worldLocationChanges.cend(); ++it)
            wl[QString::number(it.key())] = it.value();
        out["worldLocationChanges"] = wl;
    }
    if (!townOwnerChanges.isEmpty()) {
        QJsonObject to;
        for (auto it = townOwnerChanges.cbegin(); it != townOwnerChanges.cend(); ++it)
            to[QString::number(it.key() + 1)] = it.value() == 2 ? "player" : it.value() == 4 ? "enemy" : "neutral";
        out["townOwnerChanges"] = to;
    }
    if (!squadStateChanges.isEmpty()) {
        QJsonObject ss;
        for (auto it = squadStateChanges.cbegin(); it != squadStateChanges.cend(); ++it)
            ss[QString::number(it.key())] = it.value();
        out["squadStateChanges"] = ss;
    }
    if (transitionToken >= 0) out["transitionToken"] = transitionToken;
    if (deathSubject >= 0) out["deathSubject"] = deathSubject;
    if (switchedToRow >= 0) {
        out["switchedToRow"] = switchedToRow;
        out["clearedFlagFrom"] = clearedFlagFrom;
        out["clearedFlagTo"] = clearedFlagTo;
    }
    QJsonArray fRead;
    auto sortedRead = flagsRead.values();
    std::sort(sortedRead.begin(), sortedRead.end());
    for (int f : sortedRead) fRead.append(f);
    out["flagsRead"] = fRead;

    QJsonArray tArr;
    for (const auto &st : trace) {
        QJsonObject to;
        to["offset"] = st.offset;
        to["opcode"] = int(st.opcode);
        to["operand"] = int(st.operand);
        if (!st.summary.isEmpty()) to["summary"] = st.summary;
        if (st.branchTaken) to["branchTaken"] = *st.branchTaken;
        if (!st.authoredId.isEmpty()) to["authoredId"] = st.authoredId;
        tArr.append(to);
    }
    out["trace"] = tArr;
    return out;
}

QJsonObject EventDiagnostic::toJson() const {
    QJsonObject o;
    o["severity"] = severity;
    o["code"] = code;
    if (row >= 0) o["row"] = row;
    if (group >= 0) o["group"] = group;
    if (entry >= 0) o["entry"] = entry;
    if (flag >= 0) o["flag"] = flag;
    if (!authoredId.isEmpty()) o["authoredId"] = authoredId;
    o["message"] = message;
    return o;
}

namespace {

bool isCmpOp(int op) {
    return op >= 0xa0 && op <= 0xff &&
           QSet<int>{1, 2, 3, 6, 7, 11, 12, 13, 14, 15}.contains(op & 15);
}

struct VmRunner {
    const QByteArray &bytes;
    int row = 0;
    int group = -1;
    EventSimulationState &state;
    EventSimulationResult &result;
    int answerCursor = 0;
    int lastScenePlayed = -1;
    int currentAnswer = 1;
    std::array<quint16, 5> primarySub{};
    std::array<quint16, 5> secondarySub{};
    QMap<int, quint16> translations;
    int currentScenario = 0;
    int stagedScenario = 0;
    int worldLocReg = 0;
    int deathSubjectReg = 0;

    quint16 nextRand() {
        state.rngSeed = state.rngSeed * 1103515245u + 12345u;
        return quint16((state.rngSeed >> 16) & 0x7fffu);
    }

    const SimRosterCharacter *findRoster(const QVector<SimRosterCharacter> &roster, int slot) const {
        for (const auto &c : roster)
            if (c.slot == slot) return &c;
        return nullptr;
    }

    quint16 readProperty(int prop, quint16 currentDst) {
        switch (prop) {
        case 0xe4: return quint16(deathSubjectReg);
        case 0xe7: return quint16(stagedScenario);
        case 0xe8: return quint16(row);
        case 0xe9: return quint16(currentScenario);
        case 0xea: return nextRand();
        case 0xf4: return quint16(state.calendarYear);
        case 0xf5: return quint16(state.calendarMonth);
        case 0xf6: return quint16(state.calendarDay);
        case 0xf7: return currentDst;
        case 0xf8: return quint16(state.targetTown);
        case 0xf9: return quint16(worldLocReg);
        case 0xfd: return quint16((group == 1 || group == 2) ? (state.targetTown - 1) : state.targetSquad);
        case 0xfe: return quint16(state.sourceSquad);
        case 0xff: return quint16(state.chaosFrame);
        default: return 0;
        }
    }

    void writeProperty(int prop, quint16 val) {
        switch (prop) {
        case 0xe4:
            deathSubjectReg = val & 255;
            result.deathSubject = deathSubjectReg;
            break;
        case 0xe7: stagedScenario = val & 255; break;
        case 0xe8: break;
        case 0xe9: currentScenario = val & 255; break;
        case 0xf9: worldLocReg = val & 255; break;
        case 0xfd:
            if (group == 1 || group == 2) state.targetTown = (val & 255) + 1;
            else state.targetSquad = val & 255;
            break;
        case 0xfe: state.sourceSquad = val & 255; break;
        case 0xff:
            state.chaosFrame = std::clamp(int(val & 255), 0, 100);
            result.chaosAfter = state.chaosFrame;
            break;
        default: break;
        }
    }

    quint16 readGetter(int bank, qint16 arg, quint16 r7) {
        switch (bank) {
        case 1: {
            if (arg >= 0 && arg < 5 && state.squadMembers.contains(int(r7)))
                return state.squadMembers.value(int(r7))[arg];
            return 0;
        }
        case 2: { const auto *c = findRoster(state.armyRoster, arg); return c ? c->hp : 0; }
        case 3: { const auto *c = findRoster(state.armyRoster, arg); return c ? c->primaryId : 0; }
        case 4: { const auto *c = findRoster(state.armyRoster, arg); return c ? c->secondaryClass : 0; }
        case 5: { const auto *c = findRoster(state.armyRoster, arg); return c ? c->status : 0; }
        case 6: { const auto *c = findRoster(state.armyRoster, arg); return c ? c->nameCategory : 0; }
        case 7: { const auto *c = findRoster(state.opposingRoster, arg); return c ? c->hp : 0; }
        case 8: { const auto *c = findRoster(state.opposingRoster, arg); return c ? c->primaryId : 0; }
        case 9: { const auto *c = findRoster(state.opposingRoster, arg); return c ? c->secondaryClass : 0; }
        case 10: { const auto *c = findRoster(state.opposingRoster, arg); return c ? c->status : 0; }
        case 11: { const auto *c = findRoster(state.opposingRoster, arg); return c ? c->nameCategory : 0; }
        case 12: {
            const int id = std::abs(int(arg));
            if (id < 768) {
                result.flagsRead.insert(id);
                const bool on = state.flags.value(id, false);
                return (arg < 0) ? (!on ? 1 : 0) : (on ? 1 : 0);
            }
            return 0;
        }
        case 13:
            return quint16(state.squadStates.value(arg, arg < 30 ? 1 : 129));
        case 18:
            if (arg == 3) {
                if (lastScenePlayed >= 0) result.answerScenesRead.insert(lastScenePlayed);
                return quint16(currentAnswer);
            }
            return 0;
        case 19: return quint16(state.townOwners.value(arg, 0) & 2);
        case 20: return quint16(state.townOwners.value(arg, 0) & 4);
        case 21: return (state.townOwners.value(arg, 0) & 6) == 0 ? 1 : 0;
        case 23: return state.worldRoads.value(arg, false) ? 1 : 0;
        case 24: return (arg >= 0 && arg < 5) ? primarySub[arg] : 0;
        case 25: return (arg >= 0 && arg < 5) ? secondarySub[arg] : 0;
        case 26: return 0;
        case 27:
            result.transientFlagsRead.insert(arg);
            return state.transientFlags.value(arg, false) ? 1 : 0;
        case 28: { const auto *c = findRoster(state.armyRoster, arg); return c ? c->alignment : 0; }
        default: return 0;
        }
    }

    void writeSetter(int bank, qint16 arg, quint16 val) {
        switch (bank) {
        case 12:
            if (arg >= 0 && arg < 768) {
                const bool on = (val == 1);
                state.flags[arg] = on;
                result.flagChanges[arg] = on;
            }
            break;
        case 13:
            state.squadStates[arg] = val & 255;
            result.squadStateChanges[arg] = val & 255;
            break;
        case 19: {
            const int idx = int(val);
            state.townOwners[idx] = state.townOwners.value(idx, 0) | 2;
            result.townOwnerChanges[idx] = state.townOwners[idx];
            break;
        }
        case 20: {
            const int idx = int(val);
            state.townOwners[idx] = state.townOwners.value(idx, 0) | 4;
            result.townOwnerChanges[idx] = state.townOwners[idx];
            break;
        }
        case 21: {
            const int idx = int(val);
            state.townOwners[idx] = state.townOwners.value(idx, 0) & ~6;
            result.townOwnerChanges[idx] = state.townOwners[idx];
            break;
        }
        case 22:
            state.worldLocations[arg] = val & 3;
            result.worldLocationChanges[arg] = val & 3;
            break;
        case 23:
            state.worldRoads[arg] = (val != 0);
            result.worldRoadChanges[arg] = (val != 0);
            break;
        case 24: if (arg >= 0 && arg < 5) primarySub[arg] = val; break;
        case 25: if (arg >= 0 && arg < 5) secondarySub[arg] = val; break;
        case 26: translations[arg] = val; break;
        case 27:
            state.transientFlags[arg] = (val != 0);
            result.transientFlagChanges[arg] = (val != 0);
            break;
        default: break;
        }
    }

    quint16 readAltGetter(int bank, qint16 arg) {
        const int bagCap = std::clamp(state.consumableBagCapacity, 40, 254);
        switch (bank) {
        case 1:
            for (int i = 0; i < bagCap; ++i)
                if (state.consumables[i].itemId == quint16(arg)) return quint16(i);
            return 0x1ff;
        case 2: return (arg >= 0 && arg < bagCap) ? state.consumables[arg].owned : 0;
        case 3: return (arg >= 0 && arg < bagCap) ? state.consumables[arg].itemId : 0;
        case 4: return (arg >= 0 && arg < bagCap) ? state.consumables[arg].assigned : 0;
        case 5:
            for (int i = 0; i < 278; ++i)
                if (state.equipment[i].itemId == quint16(arg)) return quint16(i);
            return 0x1ff;
        case 6: return (arg >= 0 && arg < 278) ? state.equipment[arg].owned : 0;
        case 7: return (arg >= 0 && arg < 278) ? state.equipment[arg].itemId : 0;
        case 8: return (arg >= 0 && arg < 278) ? state.equipment[arg].assigned : 0;
        default: return 0;
        }
    }

    void writeAltSetter(int bank, qint16 arg, quint16 val) {
        const int bagCap = std::clamp(state.consumableBagCapacity, 40, 254);
        switch (bank) {
        case 2:
            if (arg >= 0 && arg < bagCap) state.consumables[arg].owned = quint8(val);
            break;
        case 3:
            if (arg >= 0 && arg < bagCap) state.consumables[arg].itemId = val;
            break;
        case 4:
            if (arg >= 0 && arg < bagCap) state.consumables[arg].assigned = quint8(val);
            break;
        case 6:
            if (arg >= 0 && arg < 278) state.equipment[arg].owned = quint8(val);
            break;
        case 7:
            if (arg >= 0 && arg < 278) state.equipment[arg].itemId = val;
            break;
        case 8:
            if (arg >= 0 && arg < 278) state.equipment[arg].assigned = quint8(val);
            break;
        case 9: {
            auto &roster = (val == 0) ? state.armyRoster : state.opposingRoster;
            roster.erase(std::remove_if(roster.begin(), roster.end(),
                                        [&](const SimRosterCharacter &c) { return c.slot == arg; }),
                         roster.end());
            result.charactersRemoved.append({int(arg), int(val)});
            break;
        }
        case 10:
            state.activeMissionMarkers[arg] = (val != 0);
            break;
        default: break;
        }
    }

    // Returns: 0 = finished normally (0x2F / stop), 1 = outer transition (0x11 != 1),
    // 2 = row switch (0x12), -1 = error/stalled
    int runHandler(int entry, SimulatedHandler &hInfo) {
        if (entry < 0 || (entry % 2) != 0 || entry + 2 > bytes.size()) {
            result.status = "outOfBounds";
            return -1;
        }
        int cursor = 0; // word index relative to entry
        std::array<quint16, 8> words{};
        std::array<quint16, 8> gateSaved{};
        bool hasGateSaved = false;
        std::array<quint16, 32> stack{};
        int sp = 0;

        bool guardChecked = false;
        bool hadSideEffect = false;

        while (true) {
            if (result.totalSteps >= state.maxSteps) {
                result.status = "stalledMaxSteps";
                return -1;
            }
            const int pc = entry + cursor * 2;
            if (pc < 0 || pc + 2 > bytes.size()) {
                result.status = "outOfBounds";
                return -1;
            }
            ++result.totalSteps;
            ++hInfo.stepsExecuted;
            hInfo.visitedOffsets.insert(pc);

            const quint8 op = u8(bytes, pc);
            const quint8 arg = u8(bytes, pc + 1);
            SimulatedStep step{pc, op, arg, {}, {}, hInfo.authoredId};

            auto advance = [&]() { ++cursor; };
            auto relBranch = [&]() { cursor = quint16(cursor + qint8(arg) + 1); };

            if (op == 0x00) {
                advance();
            } else if (op == 0x01) {
                relBranch();
            } else if (op == 0x02 || op == 0x03) {
                if (op == 0x03 && sp < 32) stack[sp++] = quint16(cursor);
                const quint16 delta = quint16((words[0] & 255) + (int(arg) << 8));
                cursor = quint16(cursor + delta + 1);
            } else if (op == 0x04) {
                if (sp <= 0) {
                    result.status = "outOfBounds";
                    return -1;
                }
                cursor = stack[--sp] + 1;
            } else if (op == 0x05) {
                if (sp < 32) stack[sp++] = words[arg & 7];
                advance();
            } else if (op == 0x06) {
                if (sp > 0) words[arg & 7] = stack[--sp];
                advance();
            } else if (op == 0x08) {
                const auto dest = RetailEventGate::destination(bytes, pc);
                if (!dest) {
                    result.status = "outOfBounds";
                    return -1;
                }
                const int mode = RetailEventGate::transferMode(bytes, pc);
                if (mode == 1) { gateSaved = words; hasGateSaved = true; }
                else if (mode == 2 && hasGateSaved) { words = gateSaved; hasGateSaved = false; }
                cursor = (*dest - entry) / 2;
            } else if (op == 0x10) {
                const int sel = words[0];
                SimulatedSceneLaunch launch;
                launch.selector = sel;
                launch.offset = pc;
                if (translations.contains(255)) launch.rewardToken = translations[255];
                launch.translations = translations;
                result.scenesPlayed << launch;
                hadSideEffect = true;
                lastScenePlayed = sel;
                if (state.sceneAnswers.contains(sel)) {
                    currentAnswer = state.sceneAnswers.value(sel);
                } else if (answerCursor < state.answerQueue.size()) {
                    currentAnswer = state.answerQueue[answerCursor++];
                } else {
                    currentAnswer = state.defaultAnswer;
                }
                step.summary = QString("Play cutscene %1").arg(sel);
                result.trace << step;
                // In-game yields to Director and resumes at cursor + 1 with clean registers.
                words = {};
                advance();
                continue;
            } else if (op == 0x11) {
                const int tok = (int(arg) << 8) | (words[0] & 255);
                if (tok == 1) {
                    hInfo.matched = true;
                    hInfo.stoppedDispatch = true;
                    step.summary = "Stop / restart trigger (request 1)";
                    result.trace << step;
                    return 0;
                }
                hInfo.matched = true;
                hInfo.stoppedDispatch = true;
                result.transitionToken = tok;
                result.status = "transitioned";
                step.summary = QString("Transition request %1").arg(tok);
                result.trace << step;
                return 1;
            } else if (op == 0x12) {
                const int from = words[0] & 255;
                const int to = words[0] >> 8;
                for (int f = from; f < to && f < 768; ++f) {
                    state.flags[f] = false;
                    result.flagChanges[f] = false;
                }
                hInfo.matched = true;
                hInfo.stoppedDispatch = true;
                result.switchedToRow = arg;
                result.clearedFlagFrom = from;
                result.clearedFlagTo = to;
                result.status = "switchedRow";
                step.summary = QString("Switch to event row %1 (clear flags %2..%3)").arg(arg).arg(from).arg(to);
                result.trace << step;
                return 2;
            } else if (op == 0x13) {
                hadSideEffect = true;
                step.summary = EventScript::operationText(arg);
                result.trace << step;
                advance();
                continue;
            } else if (op == 0x15) {
                hadSideEffect = true;
                result.historyEntriesAdded << int(arg);
                step.summary = QString("Record history entry %1 (%2/%3/%4)").arg(arg).arg(words[0]).arg(words[1]).arg(words[2]);
                result.trace << step;
                advance();
                continue;
            } else if (op == 0x16) {
                hadSideEffect = true;
                result.recruits << SimulatedRecruit{int(words[0]), int(arg)};
                step.summary = QString("Recruit template %1 (mode %2)").arg(words[0]).arg(arg);
                result.trace << step;
                advance();
                continue;
            } else if (op == 0x17) {
                hadSideEffect = true;
                const int delta = qint16((int(arg) << 8) | (words[0] & 255));
                result.daysDelta += delta;
                state.calendarDay += delta;
                step.summary = QString("Adjust calendar by %1 days").arg(delta);
                result.trace << step;
                advance();
                continue;
            } else if (op == 0x1c || op == 0x1d) {
                hadSideEffect = true;
                const int sec = (int(arg) << 8) | (words[1] & 255);
                result.reportSectionChanges.append({sec, op == 0x1c});
                step.summary = QString("%1 report section %2").arg(op == 0x1c ? "Include" : "Exclude").arg(sec);
                result.trace << step;
                advance();
                continue;
            } else if (op == 0x2d) {
                const bool insufficient = state.goth < words[0];
                step.branchTaken = insufficient;
                step.summary = QString("Check Goth (%1 < %2)").arg(state.goth).arg(words[0]);
                result.trace << step;
                if (insufficient) relBranch();
                else advance();
                continue;
            } else if (op == 0x2e) {
                hadSideEffect = true;
                const qint16 dec = qint16((int(arg) << 8) | (words[0] & 255));
                state.goth = quint32(std::max<qint64>(0, qint64(state.goth) - dec));
                result.gothDelta -= dec;
                step.summary = QString("Goth %1%2").arg(dec <= 0 ? "+" : "-").arg(std::abs(int(dec)));
                result.trace << step;
                advance();
                continue;
            } else if (op == 0x2f) {
                if (hadSideEffect) hInfo.matched = true;
                else if (guardChecked && hInfo.skipReason.isEmpty()) hInfo.skipReason = "Guard or condition did not match";
                return 0;
            } else if (op >= 0x60 && op <= 0x67) {
                const int dst = op & 7;
                if (arg >= 0xe4) {
                    words[dst] = readProperty(arg, words[dst]);
                } else if ((arg & 0xf8) == 0) {
                    words[dst] = words[arg & 7] & 255;
                } else {
                    words[dst] = readGetter(arg >> 3, qint16(words[arg & 7]), words[7]);
                }
                advance();
            } else if (op >= 0x68 && op <= 0x6f) {
                words[op & 7] = arg;
                advance();
            } else if (op >= 0x70 && op <= 0x77) {
                const int src = op & 7;
                hadSideEffect = true;
                if (arg >= 0xe4) {
                    writeProperty(arg, words[src]);
                } else if ((arg & 0xf8) != 0) {
                    writeSetter(arg >> 3, qint16(words[arg & 7]), words[src]);
                }
                advance();
            } else if (op >= 0x78 && op <= 0x7f) {
                const int dst = op & 7;
                if (arg < 0xe5)
                    words[dst] = readAltGetter(arg >> 3, qint16(words[arg & 7]));
                advance();
            } else if (op >= 0x80 && op <= 0x87) {
                const int src = op & 7;
                hadSideEffect = true;
                if (arg < 0xe5)
                    writeAltSetter(arg >> 3, qint16(words[arg & 7]), words[src]);
                advance();
            } else if (op >= 0x88 && op <= 0x8f) {
                const int dst = op & 7;
                words[dst] = quint16((words[dst] & 255) | (int(arg) << 8));
                advance();
            } else if (op >= 0x90 && op <= 0x97) {
                const int dst = op & 7, src = arg & 7, kind = arg >> 3;
                const quint32 a = words[dst], b = words[src];
                switch (kind) {
                case 0: words[dst] = quint16(a & b); break;
                case 1: words[dst] = quint16(a | b); break;
                case 2: words[dst] = quint16(a + b); break;
                case 3: words[dst] = quint16(a - b); break;
                case 4: words[dst] = quint16(a * b); break;
                case 5: words[dst] = b ? quint16(a / b) : 0; break;
                case 6: words[dst] = b ? quint16(a % b) : 0; break;
                default: break;
                }
                advance();
            } else if (op >= 0x98 && op <= 0x9f) {
                const int dst = op & 7, imm = arg & 31, kind = arg >> 5;
                const quint32 a = words[dst];
                switch (kind) {
                case 0: words[dst] = quint16(a & imm); break;
                case 1: words[dst] = quint16(a | imm); break;
                case 2: words[dst] = quint16(a + imm); break;
                case 3: words[dst] = quint16(a - imm); break;
                case 4: words[dst] = quint16(a * imm); break;
                case 5: words[dst] = imm ? quint16(qint32(a) / imm) : 0; break;
                case 6: words[dst] = imm ? quint16(qint32(a) % imm) : 0; break;
                default: break;
                }
                advance();
            } else if (isCmpOp(op)) {
                guardChecked = true;
                const bool zeroCmp = (op & 15) >= 12;
                const quint16 uL = words[zeroCmp ? (op & 3) : ((op >> 2) & 3)];
                const quint16 uR = zeroCmp ? 0 : words[op & 3];
                const qint16 sL = qint16(uL), sR = qint16(uR);
                bool taken = false;
                switch (op >> 4) {
                case 0xa: taken = (uL == uR); break;
                case 0xb: taken = (uL != uR); break;
                case 0xc: taken = (sL > sR); break;
                case 0xd: taken = (sL < sR); break;
                case 0xe: taken = (sL >= sR); break;
                case 0xf: taken = (sL <= sR); break;
                default: break;
                }
                step.branchTaken = taken;
                result.trace << step;
                if (taken) relBranch();
                else advance();
                continue;
            } else {
                // Keep the trace for review but never claim an unmodeled action succeeded.
                hInfo.unsupported = true;
                hInfo.skipReason = QString("Opcode 0x%1").arg(op, 2, 16, QChar('0'));
                if (op >= 0x18 && op <= 0x29) hadSideEffect = true;
                advance();
            }
        }
    }
};

void computeInventoryDiffs(const EventSimulationState &before, const EventSimulationState &after,
                           QVector<SimulatedItemChange> &out) {
    QSet<int> cIds;
    for (const auto &s : before.consumables) if (s.itemId) cIds.insert(s.itemId);
    for (const auto &s : after.consumables) if (s.itemId) cIds.insert(s.itemId);
    for (int id : cIds) {
        const int b = before.consumableOwned(id), a = after.consumableOwned(id);
        if (a != b) out << SimulatedItemChange{"consumable", id, a - b, a};
    }
    QSet<int> eIds;
    for (const auto &s : before.equipment) if (s.itemId) eIds.insert(s.itemId);
    for (const auto &s : after.equipment) if (s.itemId) eIds.insert(s.itemId);
    for (int id : eIds) {
        const int b = before.equipmentOwned(id), a = after.equipmentOwned(id);
        if (a != b) out << SimulatedItemChange{"equipment", id, a - b, a};
    }
}

} // namespace

QString SimulatedHandler::outcome() const {
    if (unsupported) return "Unsupported";
    return matched ? "Matched" : "Skipped";
}

EventSimulationResult EventSimulator::simulateProgram(const QByteArray &program, int row, int group,
                                                      const EventSimulationState &initial,
                                                      int singleEntry,
                                                      const QMap<int, QString> &authoredIds,
                                                      const QMap<int, QString> &titles) {
    EventSimulationResult res;
    res.status = "completed";
    res.row = row;
    res.group = group;
    res.chaosBefore = initial.chaosFrame;
    res.chaosAfter = initial.chaosFrame;
    EventSimulationState state = initial;

    QVector<int> entries;
    if (singleEntry >= 0) {
        entries << singleEntry;
    } else {
        const int groupCount = (program.size() >= 2 && u16(program, 0) == 2) ? 1 : 6;
        if (group < 0 || group >= groupCount || group * 2 + 2 > program.size()) {
            res.status = "invalidTable";
            res.finalState = state;
            return res;
        }
        int at = u16(program, group * 2);
        for (; at >= groupCount * 2 && at + 2 <= program.size(); at += 2) {
            if (row == 68 && group == 3 && at == 0x12) break;
            const int entry = u16(program, at);
            if (entry == 0xffff) break;
            entries << entry;
        }
    }

    VmRunner runner{program, row, group, state, res};
    for (int i = 0; i < entries.size(); ++i) {
        SimulatedHandler h;
        h.entry = entries[i];
        h.group = group;
        h.ruleIndex = i;
        h.authoredId = authoredIds.value(h.entry);
        h.title = titles.value(h.entry);
        const int rc = runner.runHandler(h.entry, h);
        if (rc < 0) { h.unsupported = true; h.skipReason = res.status; }
        res.handlers << h;
        if (rc != 0 || h.stoppedDispatch) {
            res.notReached = entries.mid(i+1);
            break;
        }
    }

    computeInventoryDiffs(initial, state, res.itemChanges);
    res.finalState = state;
    return res;
}

EventSimulationResult EventSimulator::simulateGroup(const Rom &rom, const SceneEvents &events,
                                                    int row, int group,
                                                    const EventSimulationState &initial,
                                                    int singleEntry) {
    const auto program = events.program(row);
    QMap<int, QString> authoredIds, titles;
    const auto rowEdits = events.flagEdits()[QString::number(row)].toObject();
    const auto trees = rowEdits["trees"].toArray();
    if (!trees.isEmpty() && EventAuthoring::supported(row)) {
        const auto pos = EventAuthoring::entries(events.authoredBase(row), row, trees,
                                                 rowEdits["triggers"].toObject());
        for (const auto &v : trees) {
            const auto t = v.toObject();
            const int e = pos.value(t["id"].toString(), -1);
            if (e >= 0) {
                authoredIds[e] = t["id"].toString();
                titles[e] = t["name"].toString();
            }
        }
    }
    return simulateProgram(program, row, group, initial, singleEntry, authoredIds, titles);
}

EventSimulationResult EventSimulator::simulateWorldLocation(const Rom &rom, const SceneEvents &events,
                                                            int row, int location,
                                                            const EventSimulationState &initial) {
    EventSimulationResult res;
    res.status = "completed";
    res.row = row;
    res.location = location;
    res.chaosBefore = initial.chaosFrame;
    res.chaosAfter = initial.chaosFrame;
    EventSimulationState state = initial;
    if ((row != 0 && row != 70) || location < 0) {
        res.status = "invalidTable";
        res.finalState = state;
        return res;
    }
    const auto program = events.program(row);
    if (location * 2 + 2 > program.size()) {
        res.status = "outOfBounds";
        res.finalState = state;
        return res;
    }
    const int entry = u16(program, location * 2);
    if (entry == 0 || entry + 2 > program.size()) {
        res.finalState = state;
        return res;
    }
    SimulatedHandler h;
    h.entry = entry;
    h.group = -1;
    h.ruleIndex = 0;
    h.title = QString("Location %1 arrival").arg(location);
    VmRunner runner{program, row, -1, state, res};
    if (runner.runHandler(entry, h) < 0) { h.unsupported = true; h.skipReason = res.status; }
    // Authored arrivals are a first-match prefix of pure flag tests. Use the
    // input flags because the winning transition may clear those flags.
    h.ruleIndex = -1;
    if (row == 0 && res.switchedToRow >= 0) {
        const auto rules = events.flagEdits()["0"].toObject()[QString::number(location)].toArray();
        for (int i = 0; i < rules.size(); ++i) {
            const auto ruleObj = rules[i].toObject();
            const int cMin = ruleObj.value("chaosMin").toInt(0);
            const int cMax = ruleObj.value("chaosMax").toInt(100);
            if (initial.chaosFrame < cMin || initial.chaosFrame > cMax)
                continue;
            const auto conditions = ruleObj["conditions"].toArray();
            if (std::all_of(conditions.begin(), conditions.end(), [&](const QJsonValue &value) {
                    const auto c = value.toObject();
                    return initial.flags.value(c["flag"].toInt()) == c["value"].toBool();
                })) {
                res.matchedArrivalRule = h.ruleIndex = i;
                break;
            }
        }
    }
    res.handlers << h;
    computeInventoryDiffs(initial, state, res.itemChanges);
    res.finalState = state;
    return res;
}

QSet<int> EventSimulator::referencedFlags(const QByteArray &program, int row, int group) {
    QSet<int> out;
    const auto handlers = EventScript::decode(program, row);
    for (const auto &h : handlers) {
        if (group >= 0 && h.group != group) continue;
        for (const auto &s : h.steps)
            if (s.flag >= 0 && s.flag < 768) out.insert(s.flag);
    }
    return out;
}

QVector<EventDiagnostic> EventSimulator::diagnostics(const Rom &rom, const SceneEvents &events,
                                                     const ScenePrograms &scenes,
                                                     int templateCount,
                                                     int onlyRow) {
    QVector<EventDiagnostic> out;
    const auto edits = events.flagEdits();

    // 1. Check shadowed World Map Arrival rules in Row 0.
    if (onlyRow < 0 || onlyRow == 0) {
        const auto row0 = edits["0"].toObject();
        for (auto it = row0.cbegin(); it != row0.cend(); ++it) {
            bool ok = false;
            const int loc = it.key().toInt(&ok);
            if (!ok || loc < 1 || loc > 40 || !it.value().isArray()) continue;
            const auto rules = it.value().toArray();
            bool sawUnconditional = false;
            for (int i = 0; i < rules.size(); ++i) {
                const auto rule = rules[i].toObject();
                if (sawUnconditional) {
                    out << EventDiagnostic{
                        "warning", "shadowed-world-rule", 0, -1, loc, -1, {},
                        QString("Map location %1 arrival rule #%2 is unreachable because an earlier rule has no conditions.").arg(loc).arg(i + 1),
                        EditLocation{"story-branch", loc}};
                }
                const bool hasChaosConstraint =
                    rule.value("chaosMin").toInt(0) > 0 || rule.value("chaosMax").toInt(100) < 100;
                if (rule["conditions"].toArray().isEmpty() && !hasChaosConstraint) sawUnconditional = true;
            }
        }
    }

    // 2. Check custom flag orphan reads / orphan writes across the campaign.
    if (onlyRow < 0) {
        for (const auto &fv : events.customFlags()) {
            const auto fo = fv.toObject();
            if (fo["deleted"].toBool()) continue;
            const int flagId = fo["id"].toInt(-1);
            if (flagId < 0) continue;
            const QString flagName = fo["name"].toString();
            const auto refs = EventFlagLinks::references(rom, events, scenes, -1, flagId);
            bool hasRead = false, hasWrite = false;
            for (const auto &r : refs) {
                if (r.read) hasRead = true;
                else if (!r.programReset) hasWrite = true;
            }
            if (hasWrite && !hasRead) {
                out << EventDiagnostic{
                    "warning", "flag-written-never-read", -1, -1, -1, flagId, {},
                    QString("Custom flag %1 (%2) is written but never checked anywhere.").arg(flagId).arg(flagName),
                    EditLocation{"story-flag", flagId}};
            } else if (hasRead && !hasWrite && !fo["initialValue"].toBool()) {
                out << EventDiagnostic{
                    "warning", "flag-read-never-written", -1, -1, -1, flagId, {},
                    QString("Custom flag %1 (%2) is checked but never set anywhere.").arg(flagId).arg(flagName),
                    EditLocation{"story-flag", flagId}};
            }
        }
    }

    // 3. Per-row checks: bytecode size budget, dangling templates/scenes, 0x12 reset band.
    const int templateLimit = std::max(1, templateCount);
    QSet<int> validScenes;
    for (const auto &sid : scenes.scenes()) {
        for (int sel : scenes.resource(sid).selectors) validScenes.insert(sel);
    }

    QVector<int> rowsToCheck;
    if (onlyRow >= 0) {
        rowsToCheck << onlyRow;
    } else {
        for (auto it = edits.cbegin(); it != edits.cend(); ++it) {
            bool ok = false;
            const int r = it.key().toInt(&ok);
            if (ok && r >= 0 && r < SceneEvents::rowCapacity) rowsToCheck << r;
        }
    }
    for (int row : rowsToCheck) {
        try {
            const auto bytes = events.program(row);
            if (bytes.size() > 56000) {
                out << EventDiagnostic{
                    bytes.size() > 65534 ? "error" : "warning",
                    "row-bytecode-budget", row, -1, -1, -1, {},
                    QString("Event row %1 is %2 / 65,534 bytes (approaching native 16-bit pointer limit).").arg(row).arg(bytes.size()),
                    EditLocation{"story-event", row}};
            }
        } catch (const Error &e) {
            out << EventDiagnostic{
                "error", "row-compile-error", row, -1, -1, -1, {},
                QString("Event row %1 failed to compile: %2").arg(row).arg(e.what()),
                EditLocation{"story-event", row}};
            continue;
        }

        const auto rowObj = edits[QString::number(row)].toObject();
        for (const auto &tv : rowObj["trees"].toArray()) {
            const auto tree = tv.toObject();
            const QString id = tree["id"].toString();
            const int g = tree["group"].toInt(-1);
            std::function<void(const QJsonValue &)> walk = [&](const QJsonValue &v) {
                if (v.isArray()) {
                    for (const auto &c : v.toArray()) walk(c);
                } else if (v.isObject()) {
                    const auto n = v.toObject();
                    const auto type = n["type"].toString();
                    if (type == "recruit") {
                        if (n["solo"].toBool()) {
                            const int cid = n["classId"].toInt(-1);
                            if (cid < 1 || cid > 255) {
                                out << EventDiagnostic{
                                    "error", "invalid-solo-class", row, g, -1, -1, id,
                                    QString("Rule \"%1\" recruits solo class %2, which is out of range (1..255).").arg(tree["name"].toString()).arg(cid),
                                    EditLocation{"story-event", row, -1, id}};
                            }
                        } else {
                            const int tpl = n["template"].toInt(-1);
                            if (tpl < 0 || tpl >= templateLimit) {
                                out << EventDiagnostic{
                                    "error", "dangling-template", row, g, -1, -1, id,
                                    QString("Rule \"%1\" recruits template %2, but only 0..%3 exist.").arg(tree["name"].toString()).arg(tpl).arg(templateLimit - 1),
                                    EditLocation{"story-event", row, -1, id}};
                            }
                        }
                    } else if (type == "scene" || type == "choice") {
                        const int sel = n["scene"].toInt(-1);
                        if (!validScenes.isEmpty() && !validScenes.contains(sel)) {
                            out << EventDiagnostic{
                                "error", "dangling-scene", row, g, -1, -1, id,
                                QString("Rule \"%1\" references missing cutscene %2.").arg(tree["name"].toString()).arg(sel),
                                EditLocation{"story-event", row, -1, id}};
                        }
                    }
                    for (auto i = n.cbegin(); i != n.cend(); ++i)
                        if (i.value().isArray() || i.value().isObject()) walk(i.value());
                }
            };
            walk(tree["nodes"]);
        }

        // Warn when an authored Group 0 opening rule starts the battle ahead of an active retail opening.
        if (row >= 4 && !EventAuthoring::newMissionSlot(row) && !rowObj["replace"].toBool()) {
            const auto triggers = rowObj["triggers"].toObject();
            bool hasActiveRetailOpening = false;
            try {
                const auto retailBytes = SceneEvents::retailRow(rom, row);
                for (const auto &h : EventScript::decode(retailBytes, row)) {
                    if (h.group == 0 && !triggers[QString::number(h.entry)].toObject()["disabled"].toBool()) {
                        hasActiveRetailOpening = true;
                        break;
                    }
                }
            } catch (const std::exception &) {
            }
            if (hasActiveRetailOpening) {
                std::function<bool(const QJsonValue &)> hasStartBattle = [&](const QJsonValue &v) -> bool {
                    if (v.isArray()) {
                        for (const auto &c : v.toArray())
                            if (hasStartBattle(c)) return true;
                    } else if (v.isObject()) {
                        const auto o = v.toObject();
                        if (o["type"] == "startBattlefield") return true;
                        for (auto i = o.cbegin(); i != o.cend(); ++i)
                            if ((i.value().isArray() || i.value().isObject()) && hasStartBattle(i.value()))
                                return true;
                    }
                    return false;
                };
                for (const auto &tv : rowObj["trees"].toArray()) {
                    const auto tree = tv.toObject();
                    if (tree["group"].toInt(-1) != 0 || tree["after"].toBool()) continue;
                    if (hasStartBattle(tree["nodes"])) {
                        out << EventDiagnostic{
                            "warning", "shadowed-opening-rule", row, 0, -1, -1, tree["id"].toString(),
                            QString("Opening rule \"%1\" calls Start battle before the active retail opening rule, so the retail opening will never run. Disable the retail rule if replacing it, or remove Start battle to run setup before it.")
                                .arg(tree["name"].toString()),
                            EditLocation{"story-event", row, -1, tree["id"].toString()}};
                    }
                }
            }
        }
    }
    return out;
}

} // namespace lordly
