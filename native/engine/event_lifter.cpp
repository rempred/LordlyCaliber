#include "engine/event_lifter.h"
#include "engine/event_authoring.h"
#include "engine/event_script.h"
#include <QJsonArray>
#include <QMap>
#include <QSet>
#include <array>

namespace lordly {
namespace {

bool isConditionalOp(int op) {
    return op >= 0xa0 && op <= 0xff &&
           QSet<int>{1, 2, 3, 6, 7, 11, 12, 13, 14, 15}.contains(op & 15);
}

struct Val {
    enum Kind {
        Unknown,
        Const,
        Flag,
        TransientFlag,
        Chaos,
        Answer,
        Town,
        Squad,
        SquadState,
        WorldRoad,
        TownOwner,
        Calendar,
        Random
    } kind = Unknown;
    int num = 0;
    int extra = 0; // bank / field / owner subtype
};

using Regs = std::array<Val, 8>;

bool validPc(const QByteArray &b, int pc) {
    return pc >= 0 && (pc % 2) == 0 && pc + 2 <= b.size();
}

int branchTarget(const QByteArray &b, int pc) {
    return pc + 2 + qint8(u8(b, pc + 1)) * 2;
}

int longJumpTarget(const QByteArray &b, int pc, const Regs &r) {
    if (r[0].kind != Val::Const) return -1;
    const int hi = u8(b, pc + 1);
    return int(quint16((pc + 2) / 2 + (hi << 8) + (r[0].num & 255))) * 2;
}

// Compute reachable set from a start offset (bounded to prevent runaway).
QSet<int> reachableFrom(const QByteArray &b, int start, int stopAt) {
    QSet<int> seen;
    QVector<int> work{start};
    while (!work.isEmpty() && seen.size() < 512) {
        const int pc = work.takeLast();
        if (pc == stopAt || !validPc(b, pc) || seen.contains(pc)) continue;
        seen.insert(pc);
        const int op = u8(b, pc), arg = u8(b, pc + 1);
        if (op == 0x2f || op == 0x11 || op == 0x12 || op == 0x04) continue;
        if (op == 0x01) { work << branchTarget(b, pc); continue; }
        if (op == 0x02) {
            if (pc >= 2 && u8(b, pc - 2) == 0x68)
                work << int(quint16((pc + 2) / 2 + (arg << 8) + u8(b, pc - 1))) * 2;
            continue;
        }
        if (isConditionalOp(op) || op == 0x2d) {
            work << (pc + 2) << branchTarget(b, pc);
            continue;
        }
        work << (pc + 2);
    }
    return seen;
}

int findMergePoint(const QByteArray &b, int branchA, int branchB, int stopAt) {
    if (branchA == branchB) return branchA;
    const auto reachA = reachableFrom(b, branchA, stopAt);
    const auto reachB = reachableFrom(b, branchB, stopAt);
    int best = -1;
    for (int pc : reachA) {
        if (reachB.contains(pc) && (best < 0 || pc < best))
            best = pc;
    }
    return best >= 0 ? best : stopAt;
}

QJsonObject buildCondition(const Val &lhs, const Val &rhs, int relation, int group, bool &ok) {
    ok = false;
    // Normalize literal to RHS if needed.
    Val a = lhs, b = rhs;
    int rel = relation;
    auto flipRel = [](int r) {
        switch (r) {
        case 12: return 13; // > <-> <
        case 13: return 12;
        case 14: return 15; // >= <-> <=
        case 15: return 14;
        default: return r;
        }
    };
    if (a.kind == Val::Const && b.kind != Val::Const) {
        std::swap(a, b);
        rel = flipRel(rel);
    }
    if (b.kind != Val::Const) return {};

    if (a.kind == Val::Flag) {
        int want = b.num;
        bool invert = (a.num < 0);
        int flagId = qAbs(a.num);
        if (flagId > 767) return {};
        if (rel != 10 && rel != 11) return {};
        bool eq = (rel == 10);
        bool on = (want != 0) ? eq : !eq;
        if (invert) on = !on;
        ok = true;
        return QJsonObject{{"type", "flag"}, {"flag", flagId}, {"comparison", 10}, {"value", on ? 1 : 0}};
    }
    if (a.kind == Val::TransientFlag) {
        if (rel != 10 && rel != 11) return {};
        bool eq = (rel == 10);
        bool on = (b.num != 0) ? eq : !eq;
        ok = true;
        return QJsonObject{{"type", "transientFlag"}, {"flag", a.num}, {"comparison", 10}, {"value", on ? 1 : 0}};
    }
    if (a.kind == Val::Chaos) {
        if (b.num < 0 || b.num > 100) return {};
        ok = true;
        return QJsonObject{{"type", "chaos"}, {"comparison", rel}, {"value", b.num}};
    }
    if (a.kind == Val::Answer) {
        if (b.num < 0 || b.num > 255) return {};
        ok = true;
        return QJsonObject{{"type", "answer"}, {"comparison", rel}, {"value", b.num}};
    }
    if (a.kind == Val::Town && (group == 1 || group == 2)) {
        if (b.num < 1 || b.num > 255) return {};
        ok = true;
        return QJsonObject{{"type", "town"}, {"comparison", rel}, {"value", b.num}};
    }
    if (a.kind == Val::Squad && (group == 3 || group == 4)) {
        if (b.num < 0 || b.num > 255) return {};
        ok = true;
        return QJsonObject{{"type", "squad"}, {"comparison", rel}, {"value", b.num}};
    }
    if (a.kind == Val::WorldRoad) {
        if (rel != 10 && rel != 11) return {};
        bool eq = (rel == 10);
        bool open = (b.num != 0) ? eq : !eq;
        ok = true;
        return QJsonObject{{"type", "worldRoad"}, {"road", a.num}, {"comparison", 10}, {"value", open ? 1 : 0}};
    }
    if (a.kind == Val::TownOwner) {
        if (rel != 10 && rel != 11) return {};
        bool eq = (rel == 10);
        bool matched = (b.num != 0) ? eq : !eq;
        const QString owner = a.extra == 19 ? "player" : a.extra == 20 ? "enemy" : "neutral";
        ok = true;
        return QJsonObject{{"type", "townOwner"}, {"town", a.num + 1}, {"owner", owner},
                           {"comparison", 10}, {"value", matched ? 1 : 0}};
    }
    if (a.kind == Val::Calendar) {
        const QString field = a.extra == 0xf4 ? "year" : a.extra == 0xf5 ? "month" : "day";
        ok = true;
        return QJsonObject{{"type", "calendar"}, {"field", field}, {"comparison", rel}, {"value", b.num}};
    }
    return {};
}

// Retail 46-byte consumable grant sequence (same pattern as EventScript::giftEffects).
const QByteArray &consumableGrantPattern() {
    static const QByteArray p = QByteArray::fromHex(
        "780f 69ff 8901 a106 7a10 6b63 eb10 9a41 8210 010d "
        "6a00 6928 f60a 781a bc06 871a 6e01 8612 6d00 8522 0102 9a41 01f4");
    return p;
}

// Retail 48-byte equipment grant sequence (Row 1 @0430..045E).
const QByteArray &equipmentGrantPattern() {
    static const QByteArray p = QByteArray::fromHex(
        "792f 6aff 8a01 a606 7b31 6863 f311 9b41 8331 010e "
        "6900 6a16 8a01 e60a 7839 bc06 8739 6e01 8631 6d00 8541 0102 9941 01f3");
    return p;
}

struct Lifter {
    const QByteArray &b;
    int row = 0;
    int group = 0;
    int stepsBudget = 0;
    QVector<int> unsupported;
    QString errorReason;

    bool fail(int pc, const QString &reason) {
        if (!unsupported.contains(pc)) unsupported << pc;
        if (errorReason.isEmpty()) errorReason = reason;
        return false;
    }

    bool liftSequence(int startPc, int stopPc, Regs regs, QJsonArray &outNodes, int depth) {
        if (depth > 14) return fail(startPc, "Branch nesting exceeds structured block limit");
        QSet<int> visited;
        int pc = startPc;
        while (pc != stopPc) {
            if (++stepsBudget > 512) return fail(pc, "Handler exceeds structured lifting step budget");
            if (!validPc(b, pc)) return fail(pc, "Instruction offset out of bounds");
            if (visited.contains(pc)) return fail(pc, "Looping retail bytecode cannot be lifted to acyclic blocks");
            visited.insert(pc);

            // Check retail consumable / equipment grant idioms first.
            if (b.mid(pc).startsWith(consumableGrantPattern()) && regs[7].kind == Val::Const &&
                regs[7].num >= 1 && regs[7].num <= 511) {
                outNodes.append(QJsonObject{
                    {"type", "giveItem"}, {"inventory", "consumable"},
                    {"item", regs[7].num}, {"count", 1}});
                pc += int(consumableGrantPattern().size());
                regs = {};
                continue;
            }
            if (b.mid(pc).startsWith(equipmentGrantPattern()) && regs[7].kind == Val::Const &&
                regs[7].num >= 1 && regs[7].num <= 511) {
                outNodes.append(QJsonObject{
                    {"type", "giveItem"}, {"inventory", "equipment"},
                    {"item", regs[7].num}, {"count", 1}});
                pc += int(equipmentGrantPattern().size());
                regs = {};
                continue;
            }
            // Check retail Chaos Frame delta clamp idiom (16 bytes):
            // 60ff 69dd 9011 69mm c101 0101 68mm 70ff
            if (pc + 16 <= b.size() && u16(b, pc) == 0x60ff && u8(b, pc + 2) == 0x69 &&
                u16(b, pc + 4) == 0x9011 && u8(b, pc + 6) == 0x69 && u8(b, pc + 7) == 100 &&
                u16(b, pc + 8) == 0xc101 && u16(b, pc + 10) == 0x0101 &&
                u8(b, pc + 12) == 0x68 && u8(b, pc + 13) == 100 && u16(b, pc + 14) == 0x70ff) {
                outNodes.append(QJsonObject{{"type", "chaosDelta"}, {"delta", u8(b, pc + 3)}});
                pc += 16;
                regs = {};
                continue;
            }
            // Check prepareBattlefield idiom: 68 bf; 70 e9; 70 e7; 29 00
            if (group == 0 && pc + 8 <= b.size() && u8(b, pc) == 0x68 &&
                u16(b, pc + 2) == 0x70e9 && u16(b, pc + 4) == 0x70e7 && u16(b, pc + 6) == 0x2900) {
                outNodes.append(QJsonObject{{"type", "prepareBattlefield"}, {"battlefield", u8(b, pc + 1)}});
                pc += 8;
                regs = {};
                continue;
            }

            const int op = u8(b, pc), arg = u8(b, pc + 1), reg = op & 7;

            if (op == 0x00) {
                pc += 2;
                continue;
            }
            if (op == 0x01) {
                const int target = branchTarget(b, pc);
                if (target == stopPc) return true;
                pc = target;
                continue;
            }
            if (op == 0x02) {
                const int target = longJumpTarget(b, pc, regs);
                if (target < 0) return fail(pc, "Indirect jump cannot be lifted");
                if (target == stopPc) return true;
                pc = target;
                continue;
            }
            if (op == 0x2f) {
                if (stopPc >= 0) outNodes.append(QJsonObject{{"type", "continue"}});
                return true;
            }
            if (op == 0x11) {
                if (regs[0].kind != Val::Const)
                    return fail(pc, "Dynamic transition request cannot be lifted");
                const int tok = (arg << 8) | (regs[0].num & 255);
                if (tok == 0) outNodes.append(QJsonObject{{"type", "return"}});
                else if (tok == 1) outNodes.append(QJsonObject{{"type", "stop"}});
                else if (tok == 2 && group == 0) outNodes.append(QJsonObject{{"type", "startBattlefield"}});
                else if (tok == 3 || tok == 27)
                    outNodes.append(QJsonObject{{"type", "transitionRequest"}, {"token", tok}});
                else return fail(pc, QString("Specialized transition request %1 requires raw bytecode").arg(tok));
                return true;
            }
            if (op >= 0x68 && op <= 0x6f) {
                regs[reg] = {Val::Const, arg, 0};
                pc += 2;
                continue;
            }
            if (op >= 0x88 && op <= 0x8f) {
                if (regs[reg].kind == Val::Const)
                    regs[reg].num = (regs[reg].num & 255) | (arg << 8);
                else
                    regs[reg] = {};
                pc += 2;
                continue;
            }
            if (op >= 0x60 && op <= 0x67) {
                if (arg >= 0xe4) {
                    if (arg == 0xff) regs[reg] = {Val::Chaos, 0, 0};
                    else if (arg == 0xf8) regs[reg] = {Val::Town, 0, 0};
                    else if (arg == 0xfd) regs[reg] = {Val::Squad, 0, 0};
                    else if (arg == 0xf4 || arg == 0xf5 || arg == 0xf6) regs[reg] = {Val::Calendar, 0, arg};
                    else if (arg == 0xea) regs[reg] = {Val::Random, 0, 0};
                    else return fail(pc, QString("Unsupported property read 0x%1 in retail handler").arg(arg, 2, 16, QChar('0')));
                } else {
                    const int bank = arg >> 3;
                    const Val idx = regs[arg & 7];
                    if (bank == 0) {
                        regs[reg] = idx;
                        if (regs[reg].kind == Val::Const) regs[reg].num &= 255;
                    } else if (bank == 12 && idx.kind == Val::Const) {
                        regs[reg] = {Val::Flag, qint16(idx.num), 0};
                    } else if (bank == 18 && idx.kind == Val::Const && idx.num == 3) {
                        regs[reg] = {Val::Answer, 0, 0};
                    } else if (bank == 19 || bank == 20 || bank == 21) {
                        if (idx.kind != Val::Const) return fail(pc, "Dynamic town ownership read");
                        regs[reg] = {Val::TownOwner, idx.num, bank};
                    } else if (bank == 23 && idx.kind == Val::Const) {
                        regs[reg] = {Val::WorldRoad, idx.num, 0};
                    } else if (bank == 27 && idx.kind == Val::Const) {
                        regs[reg] = {Val::TransientFlag, idx.num, 0};
                    } else {
                        return fail(pc, QString("Getter bank %1 requires raw bytecode").arg(bank));
                    }
                }
                pc += 2;
                continue;
            }
            if (op >= 0x70 && op <= 0x77) {
                const Val v = regs[reg];
                if (arg == 0xff) {
                    if (v.kind != Val::Const || v.num < 0 || v.num > 100)
                        return fail(pc, "Dynamic Chaos Frame write");
                    outNodes.append(QJsonObject{{"type", "chaos"}, {"value", v.num}});
                } else if (arg == 0xe4 && group == 4 && v.kind == Val::Const && v.num >= 0 && v.num <= 255) {
                    outNodes.append(QJsonObject{{"type", "deathSubject"}, {"subject", v.num}});
                } else if (arg >= 0xe4) {
                    return fail(pc, QString("Property write 0x%1 requires raw bytecode").arg(arg, 2, 16, QChar('0')));
                } else {
                    const int bank = arg >> 3;
                    const Val idx = regs[arg & 7];
                    if (bank == 12 && idx.kind == Val::Const && v.kind == Val::Const &&
                        idx.num >= 0 && idx.num <= 767) {
                        outNodes.append(QJsonObject{{"type", "flag"}, {"flag", idx.num}, {"value", v.num == 1 ? 1 : 0}});
                    } else if (bank == 13 && idx.kind == Val::Const && v.kind == Val::Const &&
                               idx.num >= 0 && idx.num <= 255) {
                        outNodes.append(QJsonObject{{"type", "squadState"}, {"squad", idx.num},
                                                    {"present", (v.num & 1) != 0}, {"hostile", (v.num & 128) != 0}});
                    } else if (bank == 22 && idx.kind == Val::Const && v.kind == Val::Const &&
                               idx.num >= 1 && idx.num <= 40) {
                        outNodes.append(QJsonObject{{"type", "worldLocationState"}, {"location", idx.num}, {"state", v.num & 3}});
                    } else if (bank == 23 && idx.kind == Val::Const && v.kind == Val::Const &&
                               idx.num >= 1 && idx.num <= 127) {
                        outNodes.append(QJsonObject{{"type", "worldRoad"}, {"road", idx.num}, {"open", v.num != 0}});
                    } else if ((bank == 24 || bank == 25 || bank == 26) && idx.kind == Val::Const && v.kind == Val::Const) {
                        const QString slot = bank == 24 ? "primaryClass" : bank == 25 ? "secondaryClass" : "rewardText";
                        outNodes.append(QJsonObject{{"type", "sceneSubstitution"}, {"slot", slot},
                                                    {"index", idx.num}, {"value", v.num}});
                    } else if (bank == 27 && idx.kind == Val::Const && v.kind == Val::Const &&
                               idx.num >= 0 && idx.num <= 255) {
                        outNodes.append(QJsonObject{{"type", "transientFlag"}, {"flag", idx.num}, {"value", v.num != 0 ? 1 : 0}});
                    } else {
                        return fail(pc, QString("Setter bank %1 requires raw bytecode").arg(bank));
                    }
                }
                pc += 2;
                continue;
            }
            if (op == 0x10) {
                if (regs[0].kind != Val::Const || arg != 0)
                    return fail(pc, "Cutscene launch with dynamic ID or special flags");
                outNodes.append(QJsonObject{{"type", "scene"}, {"scene", regs[0].num}});
                regs = {};
                pc += 2;
                continue;
            }
            if (op == 0x16 && arg <= 1 && regs[0].kind == Val::Const) {
                outNodes.append(QJsonObject{{"type", "recruit"}, {"template", regs[0].num}, {"mode", arg}});
                pc += 2;
                // Consume paired retail recruitment modal 0x13 0x16 if immediately following.
                if (validPc(b, pc) && u8(b, pc) == 0x13 && u8(b, pc + 1) == 22)
                    pc += 2;
                continue;
            }
            if (op == 0x2e && regs[0].kind == Val::Const) {
                const int dec = qint16((arg << 8) | (regs[0].num & 255));
                outNodes.append(QJsonObject{{"type", "goth"}, {"amount", -dec}});
                pc += 2;
                continue;
            }
            if (op == 0x17 && regs[0].kind == Val::Const) {
                const int days = qint16((arg << 8) | (regs[0].num & 255));
                outNodes.append(QJsonObject{{"type", "days"}, {"amount", days}});
                pc += 2;
                continue;
            }
            if (op == 0x15 && regs[0].kind == Val::Calendar && regs[1].kind == Val::Calendar && regs[2].kind == Val::Calendar) {
                outNodes.append(QJsonObject{{"type", "historyEntry"}, {"entry", arg}});
                pc += 2;
                continue;
            }
            if ((op == 0x1c || op == 0x1d) && regs[1].kind == Val::Const) {
                const int sec = (arg << 8) | (regs[1].num & 255);
                outNodes.append(QJsonObject{{"type", "reportSection"}, {"section", sec}, {"include", op == 0x1c}});
                pc += 2;
                continue;
            }
            if (op == 0x1e && regs[0].kind == Val::Const) {
                outNodes.append(QJsonObject{{"type", "reportVariant"},
                                            {"subject", regs[0].num & 255},
                                            {"variant", arg}});
                pc += 2;
                continue;
            }
            if (op == 0x1f) {
                outNodes.append(QJsonObject{{"type", "reportScene"}, {"scene", arg}});
                pc += 2;
                continue;
            }
            if (op == 0x22 && regs[0].kind == Val::Const && (regs[0].num & 255) >= 1 && arg >= 1) {
                outNodes.append(QJsonObject{{"type", "promoteClass"},
                                            {"matchClass", arg},
                                            {"newPrimary", regs[0].num & 255},
                                            {"newSecondary", (regs[0].num >> 8) & 255}});
                pc += 2;
                continue;
            }
            // Self-contained non-branching retail steps (modals, legion init, sound/UI triggers)
            // can be preserved verbatim as opaque rawStep nodes so surrounding logic lifts cleanly.
            if (op == 0x13 || op == 0x18 || op == 0x20 || op == 0x21 || op == 0x29) {
                outNodes.append(QJsonObject{
                    {"type", "rawStep"},
                    {"hex", QString::fromLatin1(b.mid(pc, 2).toHex())}});
                pc += 2;
                continue;
            }
            if (op == 0x2d && regs[0].kind == Val::Const) {
                const int taken = branchTarget(b, pc);
                const int fall = pc + 2;
                const int merge = findMergePoint(b, fall, taken, stopPc);
                QJsonArray thenNodes, elseNodes;
                if (!liftSequence(fall, merge, regs, thenNodes, depth + 1)) return false;
                if (!liftSequence(taken, merge, regs, elseNodes, depth + 1)) return false;
                QJsonObject ifNode{
                    {"type", "if"},
                    {"condition", QJsonObject{{"type", "goth"}, {"comparison", 14}, {"amount", regs[0].num}}},
                    {"then", thenNodes},
                    {"else", elseNodes}};
                outNodes.append(ifNode);
                if (merge == stopPc) return true;
                pc = merge;
                regs = {};
                continue;
            }
            if (isConditionalOp(op)) {
                const int rel = op >> 4;
                const bool zeroCmp = (op & 15) >= 12;
                const Val lhs = zeroCmp ? regs[op & 3] : regs[(op >> 2) & 3];
                const Val rhs = zeroCmp ? Val{Val::Const, 0, 0} : regs[op & 3];
                bool condOk = false;
                const auto cond = buildCondition(lhs, rhs, rel, group, condOk);
                if (!condOk)
                    return fail(pc, QString("Condition at @%1 uses unsupported VM state").arg(pc, 4, 16, QChar('0')));
                const int taken = branchTarget(b, pc);
                const int fall = pc + 2;
                const int merge = findMergePoint(b, taken, fall, stopPc);
                QJsonArray thenNodes, elseNodes;
                if (!liftSequence(taken, merge, regs, thenNodes, depth + 1)) return false;
                if (!liftSequence(fall, merge, regs, elseNodes, depth + 1)) return false;
                outNodes.append(QJsonObject{
                    {"type", "if"}, {"condition", cond},
                    {"then", thenNodes}, {"else", elseNodes}});
                if (merge == stopPc) return true;
                pc = merge;
                regs = {};
                continue;
            }
            return fail(pc, QString("Opcode 0x%1 at @%2 requires raw bytecode").arg(op, 2, 16, QChar('0')).arg(pc, 4, 16, QChar('0')));
        }
        return true;
    }
};

// Fold `scene(S); if (answer == A1) { ... } else if (answer == A2) { ... }` chains
// into structured multi-branch `choice` nodes for any answer values 0..255.
void foldChoices(QJsonArray &nodes) {
    for (int i = 0; i < nodes.size(); ++i) {
        auto n = nodes[i].toObject();
        if (n["type"] == "if") {
            auto t = n["then"].toArray(), e = n["else"].toArray();
            foldChoices(t);
            foldChoices(e);
            n["then"] = t;
            n["else"] = e;
            nodes[i] = n;
        } else if (n["type"] == "choice") {
            auto branches = n["branches"].toArray();
            for (int b = 0; b < branches.size(); ++b) {
                auto br = branches[b].toObject();
                auto bn = br["nodes"].toArray();
                foldChoices(bn);
                br["nodes"] = bn;
                branches[b] = br;
            }
            n["branches"] = branches;
            if (n.contains("otherwise")) {
                auto oth = n["otherwise"].toArray();
                foldChoices(oth);
                n["otherwise"] = oth;
            }
            nodes[i] = n;
        }
    }
    for (int i = 0; i + 1 < nodes.size(); ++i) {
        const auto cur = nodes[i].toObject();
        const auto next = nodes[i + 1].toObject();
        if (cur["type"] != "scene" || next["type"] != "if") continue;
        auto isAnswerEq = [](const QJsonObject &ifNode) {
            const auto cond = ifNode["condition"].toObject();
            return ifNode["type"] == "if" && cond["type"] == "answer" &&
                   cond["comparison"].toInt(10) == 10 && cond.contains("value");
        };
        if (!isAnswerEq(next)) continue;

        QJsonArray branches;
        QJsonArray tailElse;
        QJsonObject cursor = next;
        while (true) {
            const int ans = cursor["condition"].toObject()["value"].toInt(-1);
            if (ans < 0 || ans > 255) break;
            branches.append(QJsonObject{{"answer", ans}, {"nodes", cursor["then"].toArray()}});
            const auto elseArr = cursor["else"].toArray();
            if (elseArr.size() == 1 && isAnswerEq(elseArr[0].toObject())) {
                cursor = elseArr[0].toObject();
                continue;
            }
            tailElse = elseArr;
            break;
        }
        if (branches.isEmpty()) continue;

        // Preserve canonical binary (1 / 255) 2-arm folding when there is a single answer check.
        QJsonObject choiceNode{{"type", "choice"}, {"scene", cur["scene"]}};
        if (branches.size() == 1) {
            const int ans = branches[0].toObject()["answer"].toInt(-1);
            if (ans == 1 || ans == 255) {
                branches.append(QJsonObject{{"answer", ans == 1 ? 255 : 1}, {"nodes", tailElse}});
                choiceNode["branches"] = branches;
            } else {
                choiceNode["branches"] = branches;
                if (!tailElse.isEmpty())
                    choiceNode["otherwise"] = tailElse;
            }
        } else {
            choiceNode["branches"] = branches;
            if (!tailElse.isEmpty())
                choiceNode["otherwise"] = tailElse;
        }
        nodes[i] = choiceNode;
        nodes.removeAt(i + 1);
    }
}

} // namespace

EventLiftResult EventLifter::lift(const QByteArray &program, int row, int group, int entry,
                                  const QString &name, const QString &id) {
    EventLiftResult result;
    if (!EventAuthoring::supported(row)) {
        result.reason = "This row does not use editable group handlers";
        return result;
    }
    if (!validPc(program, entry)) {
        result.reason = "Handler entry offset is out of bounds";
        return result;
    }

    int pc = entry;
    int target = -1;
    // Detect standard retail leading target guard:
    // 61 f8/fd; 6a target; a6 01; 2f 00
    if (group >= 1 && group <= 4 && pc + 8 <= program.size() &&
        u8(program, pc) == 0x61 &&
        u8(program, pc + 1) == (group <= 2 ? 0xf8 : 0xfd) &&
        u8(program, pc + 2) == 0x6a &&
        u16(program, pc + 4) == 0xa601 &&
        u16(program, pc + 6) == 0x2f00) {
        target = u8(program, pc + 3);
        pc += 8;
    }

    Lifter lifter{program, row, group};
    QJsonArray nodes;
    if (!lifter.liftSequence(pc, -1, {}, nodes, 0)) {
        result.unsupportedOffsets = lifter.unsupported;
        result.reason = lifter.errorReason;
        return result;
    }
    foldChoices(nodes);

    QJsonObject tree;
    tree["id"] = id.isEmpty() ? QString("lifted-%1-%2").arg(group).arg(entry, 4, 16, QChar('0')) : id;
    tree["name"] = name.trimmed().isEmpty() ? QString("Converted rule @%1").arg(entry, 4, 16, QChar('0')).toUpper() : name.trimmed();
    tree["group"] = group;
    if (target >= 0) tree["target"] = target;
    tree["relativeTo"] = entry;
    tree["after"] = false;
    tree["nodes"] = nodes;

    // Verify lifted tree compiles cleanly with EventAuthoring!
    try {
        EventAuthoring::compile(program, row, QJsonArray{tree}, QJsonObject{});
    } catch (const Error &e) {
        result.reason = QString("Lifted tree failed validation: %1").arg(e.what());
        return result;
    }

    result.ok = true;
    result.tree = tree;
    return result;
}

} // namespace lordly
