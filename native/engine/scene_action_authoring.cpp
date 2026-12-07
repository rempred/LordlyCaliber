#include "engine/scene_action_control.h"
#include "engine/scene_actions.h"
#include <algorithm>
#include <functional>
#include <optional>
namespace lordly {
namespace {
QVector<DirectorCommand> waitForClosedWindow(quint32 id) {
    // Closing marks a resource for release. While it exists the query returns
    // 0 or 2. Once gone it returns 1 or 3, depending on its final shared status.
    return {{0,0,{}}, {0,0x80000002,{}}, {0,0x80000000,{}},
            {0,0x10,{1,0,id}}, {0,0x10,{1,2,id}}, {0,0,{}},
            {0,0x80000002,{}}, {0,0x80000002,{}}, {0,0x80000000,{}}};
}
}
namespace action_detail {
namespace {
bool uncertainControl(const DirectorCommand &c) {
    return (Directors::grammar()[c.opcode].queryWords && c.opcode != 0xe && c.opcode != 0xb5) ||
           c.opcode == 0x56 || c.opcode == 0x59 || c.opcode == 0x99 || c.opcode == 0x9a ||
           c.opcode == 0xbb || c.opcode == 0x39 || c.opcode == 0x80000003 || c.opcode == 0x80000005;
}
} // namespace
int dialogueLength(const DirectorProgram &p, int index) {
    const auto &c = p.commands;
    if (index < 0 || index + 5 >= c.size() || c[index].opcode != 0xbf)
        return 0;
    const auto id = c[index].operands[0];
    if (id > 255 || c[index + 1].opcode != 0 || c[index + 2].opcode != 0x80000002 ||
        c[index + 3].opcode != 0x80000000 || c[index + 4].opcode != 0x10)
        return 0;
    int base = 0;
    if (index + 6 < c.size() && c[index + 4].operands == QVector<quint32>{0, 2, id} &&
        c[index + 5].opcode == 6 && c[index + 5].operands == QVector<quint32>{id} &&
        c[index + 6].opcode == 5 && c[index + 6].operands == QVector<quint32>{id})
        base = 7;
    else if (c[index + 4].operands == QVector<quint32>{0, 1, id} &&
             c[index + 5].opcode == 5 && c[index + 5].operands == QVector<quint32>{id})
        base = 6;
    if (!base)
        return 0;
    const auto wait = waitForClosedWindow(id);
    const int after = index + base;
    if (after + wait.size() <= c.size() &&
        std::equal(wait.begin(), wait.end(), c.begin() + after, [](const auto &a, const auto &b) {
            return a.opcode == b.opcode && a.operands == b.operands;
        }))
        return base + int(wait.size());
    return base;
}
} // namespace action_detail
DirectorProgram SceneActions::upgradeDialogueExit(const DirectorProgram &p, int command) {
    // Only migrate a saved high-level line immediately followed by release.
    // Its older seven-command form remains readable everywhere else.
    auto commands = p.commands;
    bool changed = false;
    const int last = int(p.commands.size()) - 8;
    const int first = command < 0 ? 0 : command;
    for (int i = command < 0 ? last : std::min(command, last); i >= first; --i) {
        if (p.commands[i + 7].opcode != 0x7d || action_detail::dialogueLength(p, i) != 7)
            continue;
        const auto &window = p.commands[i].operands;
        if (window[1] != 5 || window[12] != 1)
            continue;
        const auto wait = waitForClosedWindow(window[0]);
        for (auto it = wait.crbegin(); it != wait.crend(); ++it)
            commands.insert(i + 7, *it);
        changed = true;
    }
    if (!changed)
        return p;
    return DirectorProgram::decode(DirectorProgram{commands, {}}.encode());
}
namespace action_detail {
bool completeImageTransitionWait(const DirectorProgram &p, int index) {
    const auto &c = p.commands;
    return index >= 0 && index + 3 < c.size() && c[index].opcode == 0 &&
           c[index + 1].opcode == 0x80000002 && c[index + 2].opcode == 0x80000000 &&
           c[index + 3].opcode == 0x54 && c[index + 3].operands == QVector<quint32>{0, 0};
}
int actionCompletion(const DirectorProgram &p, int index) {
    const auto &c = p.commands;
    if(index>=0&&index+3<c.size()&&c[index].opcode==0&&c[index+1].opcode==0x80000002&&c[index+2].opcode==0x80000000&&
       c[index+3].opcode==0x8f&&((c[index+3].operands[2]&0xffff0000U)==SceneActions::storyFlagTag || (c[index+3].operands[2]&0xffff0000U)==0x4c4d0000U))return 4;
    if (index < 0 || index + 4 >= c.size())
        return 0;
    if ((c[index].opcode == 7 || c[index].opcode == 0x1b || c[index].opcode == 3) &&
        c[index + 1].opcode == 0 && c[index + 2].opcode == 0x80000002 &&
        c[index + 3].opcode == 0x80000000) {
        const auto &query = c[index + 4];
        if (c[index].opcode == 7 && query.opcode == 0x11 &&
            query.operands == QVector<quint32>{0, 0, c[index].operands[0]})
            return 5;
        if (c[index].opcode == 3 && c[index].operands[0] < 28 && query.opcode == 0x0f &&
            query.operands == QVector<quint32>{0, 0, c[index].operands[0]})
            return 5;
        if (c[index].opcode == 0x1b && query.opcode == 0x7f &&
            query.operands == QVector<quint32>{0, 0})
            return 5;
    }
    if (c[index].opcode == 0x2c && index + 6 < c.size() && c[index].operands[4] >= 1 &&
        c[index].operands[4] <= 65535 && c[index + 1].opcode == 1 && c[index + 2].opcode == 0 &&
        c[index + 3].opcode == 0x80000002 && c[index + 4].opcode == 0x80000000 &&
        c[index + 5].opcode == 0xe &&
        c[index + 5].operands == QVector<quint32>{2, c[index].operands[4]} &&
        c[index + 6].opcode == 2)
        return 7;
    return 0;
}
QVector<CounterState> counterStates(const DirectorProgram &program) {
    QVector<CounterState> result(program.commands.size());
    const auto choices = SceneActions::choices(program);
    std::function<CounterState(int, int, CounterState)> walk;
    walk = [&](int begin, int end, CounterState state) {
        int queriesSinceYield = 0;
        bool externalControl = !state.known;
        for (int i = begin; i < end; ++i) {
            result[i] = state;
            const auto choice = std::find_if(choices.begin(), choices.end(),
                                             [i](const auto &v) { return v.command == i; });
            if (choice != choices.end()) {
                for (int n = i + 1; n < choice->end; ++n)
                    result[n] = {false, -1, 0};
                const CounterState entry{state.known && state.arm < 0, -1, 0};
                const auto first = walk(choice->firstBegin, choice->firstEnd, entry);
                result[choice->firstEnd] = first;
                const auto second = walk(choice->secondBegin, choice->secondEnd, entry);
                result[choice->secondEnd] = second;
                state = {first.known && second.known && first.arm < 0 && second.arm < 0, -1, 0};
                queriesSinceYield = 1;
                i = choice->end - 1;
                continue;
            }
            const auto &c = program.commands[i];
            const int dialogue = dialogueLength(program, i);
            const int completion = dialogue ? dialogue
                                   : completeImageTransitionWait(program, i)
                                       ? 4
                                       : actionCompletion(program, i);
            if (completion) {
                const auto after =
                    CounterState{state.known && state.arm < 0, state.arm, state.target};
                for (int n = 1; n < completion; ++n)
                    result[i + n] = {false, state.arm, state.target};
                state = after;
                queriesSinceYield = 1;
                i += completion - 1;
                continue;
            }
            if (c.opcode == 0x80000000)
                queriesSinceYield = 0;
            if (c.opcode == 1)
                state = {!externalControl, i, 0};
            else if (c.opcode == 2)
                state = {!externalControl, -1, 0};
            else if (c.opcode == 0xe || c.opcode == 0xb5) {
                if (++queriesSinceYield > 1 || state.arm < 0 ||
                    (c.operands[0] != 0 && c.operands[0] != 2) ||
                    qint32(c.operands[1]) < state.target)
                    state.known = false;
                state.target = qint32(c.operands[1]);
            } else if (c.opcode == 0x56) {
                // Resynchronization scan mode only changes failure-scan target selection;
                // it does not touch the registered counter.
            } else if (Directors::grammar()[c.opcode].queryWords) {
                // Non-counter queries never modify s->counter. When disarmed (arm < 0),
                // check whether a failed condition could skip over a counter arm/reset.
                if (state.arm >= 0) {
                    state.known = false;
                } else if (state.known) {
                    bool touchesCounter = false;
                    for (int k = i + 1; k < end; ++k) {
                        const auto opk = program.commands[k].opcode;
                        if (opk == 0x80000002)
                            break;
                        if (opk == 1 || opk == 2 || opk == 0xe || opk == 0xb5 || opk == 0x99 ||
                            opk == 0x9a || opk == 0xbb || opk == 0x39 || opk == 0x80000003) {
                            touchesCounter = true;
                            break;
                        }
                    }
                    if (touchesCounter)
                        state.known = false;
                }
            } else if (c.opcode == 0x59) {
                state.known = false;
            } else if (c.opcode == 0x80000005 && !c.operands.isEmpty()) {
                // At a retail label, preserve disarmed state if at least one local 0x59 targets it,
                // all incoming jumps precede this label and were known-disarmed, and fallthrough is
                // known-disarmed (or preceded immediately by an unconditional 0x59 jump).
                const qint32 targetLabel = qint32(c.operands[0]);
                bool allSourcesDisarmed = (i > begin && program.commands[i - 1].opcode == 0x59)
                                              ? true
                                              : (state.known && state.arm < 0);
                bool anyJump = false;
                for (int k = begin; k < end; ++k) {
                    const auto &jk = program.commands[k];
                    if (jk.opcode == 0x59 && !jk.operands.isEmpty() &&
                        qint32(jk.operands[0]) == targetLabel) {
                        anyJump = true;
                        if (k >= i || !result[k].known || result[k].arm >= 0) {
                            allSourcesDisarmed = false;
                            break;
                        }
                    }
                }
                if (!anyJump) {
                    externalControl = true;
                    state = {false, -1, 0};
                    result[i] = state;
                } else if (!externalControl && allSourcesDisarmed) {
                    state = {true, -1, 0};
                    result[i] = state;
                } else {
                    state = {false, -1, 0};
                    result[i] = state;
                }
            } else if (uncertainControl(c)) {
                externalControl = true;
                state.known = false;
            }
            else if (state.arm >= 0 && c.opcode == 0x80000000 &&
                     (i + 1 == program.commands.size() || (program.commands[i + 1].opcode != 0xe &&
                                                           program.commands[i + 1].opcode != 0xb5)))
                state.known = false;
        }
        return state;
    };
    walk(0, int(program.commands.size()), {});
    return result;
}
QVector<int> remainingGates(const DirectorProgram &program, int before, qint64 previous) {
    QVector<int> gates;
    for (int i = before; i < program.commands.size(); ++i) {
        const auto &c = program.commands[i];
        if (c.opcode == 2)
            return gates;
        if (c.opcode == 1 || c.opcode == 0x7d || c.opcode == 0x80000001 || uncertainControl(c))
            break;
        if (c.opcode == 0xe || c.opcode == 0xb5) {
            const qint64 target = qint32(c.operands[1]);
            if (i == 0 || program.commands[i - 1].opcode != 0x80000000 ||
                (c.operands[0] != 0 && c.operands[0] != 2) || target < previous)
                break;
            previous = target;
            gates << i;
        }
    }
    throw Error("The shared counter has no unambiguous reset after this position.");
}
void shiftGates(DirectorProgram &program, const QVector<int> &gates, qint64 delta) {
    for (int i : gates) {
        const auto target = qint64(qint32(program.commands[i].operands[1])) + delta;
        if (target < 0 || target > 0x7fffffff)
            throw Error("This wait would move a counter deadline outside its supported range.");
        program.commands[i].operands[1] = quint32(target);
    }
}
int setupEnd(const DirectorProgram &program) {
    int lead = 0;
    const auto &c = program.commands;
    while (lead < c.size() && (c[lead].opcode == 0x80000006 || c[lead].opcode == 0x80000007))
        ++lead;
    if ((program.resourceClass() == 4 || program.resourceClass() == 5) && lead + 1 < c.size() &&
        ((c[lead].opcode == 0x35 && c[lead + 1].opcode == 0x36) ||
         (c[lead].opcode == 0x36 && c[lead + 1].opcode == 0x35)))
        lead += 2;
    return lead;
}
} // namespace action_detail
namespace {
bool hasFollowingYieldBarrier(const DirectorProgram &p, int before) {
    // The recovered failure scanner visits raw operand words too. Require its
    // first yield and immediately preceding barrier to be actual commands.
    const int first = p.commands[before].word;
    for (int word = first; word < p.source.size() / 4; ++word) {
        if (u32(p.source, word * 4) != 0x80000000)
            continue;
        for (int i = before + 1; i < p.commands.size(); ++i)
            if (p.commands[i].word == word && p.commands[i - 1].opcode == 0x80000002)
                return true;
        return false;
    }
    return false;
}
QString waitReason(const DirectorProgram &p, int before, const action_detail::CounterState &state) {
    if (!state.known)
        return "Inside a retail branch with uncertain timer state; place this step after the next "
               "Wait or timer reset.";
    try {
        if (state.arm >= 0)
            action_detail::remainingGates(p, before, state.target);
        if (hasFollowingYieldBarrier(p, before))
            return {};
        const int first = p.commands[before].word;
        for (int word = first; word < p.source.size() / 4; ++word)
            if (u32(p.source, word * 4) == 0x80000000)
                return "The next frame yield has no adjacent condition barrier; adding a bare Wait "
                       "here could restart the scene.";
    } catch (const std::exception &e) {
        return QString::fromUtf8(e.what());
    }
    return "There is no later frame yield to hold a bare Wait at this boundary.";
}
std::optional<quint32> spriteReference(const DirectorCommand &c) {
    if (c.opcode == 0x8e || c.opcode == 0x8f) {
        const auto word = c.operands[c.opcode == 0x8e ? 0 : 2];
        const auto tag = word & 0xffff0000U;
        if (tag == 0x4c4d0000U || (c.opcode == 0x8e &&
            (tag == 0x4c4e0000U || tag == 0x4c500000U || tag == 0x4c510000U || tag == 0x4c540000U)))
            return word & 0xffffU;
    }
    const bool narrow = c.opcode == 0x46 || c.opcode == 0x63 || c.opcode == 0x64;
    if (!narrow && c.opcode != 0x65 && c.opcode != 0x66)
        return {};
    auto value = c.operands[c.opcode == 0x65 ? 2 : 0];
    if ((value & 0xffffff00U) == 0x08880000U)
        return value; // Keep the launch translation, not its token's low byte.
    if (narrow)
        value = quint8(value);
    return value < 30 ? std::optional<quint32>(value) : std::nullopt;
}
DirectorCommand command(quint32 op, QVector<quint32> operands = {}) {
    return {0, op, std::move(operands)};
}
std::optional<quint32> ribbonReference(const DirectorCommand &c) {
    quint32 value;
    if (c.opcode >= 0x49 && c.opcode <= 0x4c)
        value = c.operands[c.opcode == 0x4c ? 2 : 0];
    else if (c.opcode == 0x63 && c.operands[7] == quint32(-1) && c.operands[8] != quint32(-1))
        value = c.operands[8];
    else
        return {};
    if ((value & 0xffffff00U) == 0x08880000U || value < 20)
        return value;
    return {};
}
} // namespace
QMap<quint32, QString> SceneActions::kinds() {
    return {{SetStoryFlag,"Set story flag"},{WaitStoryFlag,"Wait for story flag"},
            {3, "Play Actor animation / set position"},
            {0x14, "Create Actor"},
            {0x2a, "Create class Actor"},
            {7, "Move Actor"},
            {0x35, "Background camera"},
            {0x36, "Actor camera"},
            {0x2c, "Camera pan and zoom"},
            {0x1b, "Screen fade"},
            {0x1d, "Scale Actor"},
            {0x48, "Actor opacity"},
            {0xe, "Wait"},
            {0xb5, "Wait (A button can skip)"},
            {0xbf, "Dialogue"},
            {Choice, "Choice (two options)"},
            {0x13, "Release Actor"},
            {0x15, "Turn Actor"},
            {0x1c, "Room Actor channel"},
            {0x46, "Create scene sprite"},
            {PlaceSprite, "Place sprite"}, {MoveSprite, "Move sprite"}, {WaitSprite, "Wait for sprite movement"},
            {0x76, "Pan and zoom image"},
            {0x50, "Image transition"},
            {0x54, "Wait for image transition"},
            {0x3a, "Construct scene image"},
            {0x49, "Create path ribbon"},
            {0x4a, "Set path ribbon endpoint"},
            {0x4b, "Release path ribbon"},
            {0x63, "Create rotated scene sprite"},
            {RotateSprite, "Rotate scene sprite"},
            {CreatePathSprite, "Create sprite with path heading"},
            {OrientSprite, "Set sprite heading from path"},
            {0x64, "Set scene sprite pose"},
            {0x66, "Release scene sprite"}};
}
QVector<SceneActionPosition> SceneActions::positions(const DirectorProgram &p) {
    QVector<SceneActionPosition> result;
    const auto actions = inspect(p);
    const auto choices = SceneActions::choices(p);
    const auto states = action_detail::counterStates(p);
    const int lead = action_detail::setupEnd(p);
    for (int i = lead; i < p.commands.size(); ++i) {
        const auto &c = p.commands[i];
        QString name;
        for (const auto &a : actions)
            if (a.command == i) {
                name = a.name;
                break;
            }
        if (c.opcode == 0x7d || (c.opcode == 0x39 && c.operands == QVector<quint32>{0}))
            name = "scene exit";
        QString branch;
        for (const auto &choice : choices) {
            const int option = choice.option(i);
            if (!option)
                continue;
            branch = QString("After option %1 (choice at word %2) · ")
                         .arg(option)
                         .arg(p.commands[choice.command].word);
            if (i == choice.firstEnd || i == choice.secondEnd)
                name = "end of branch";
        }
        if (name.isEmpty())
            continue;
        const auto reason = waitReason(p, i, states[i]);
        const bool canDialogue = states[i].known && states[i].arm < 0;
        result << SceneActionPosition{i,
                                      branch + QString("Before %1 · word %2").arg(name).arg(c.word),
                                      reason.isEmpty(), reason, canDialogue};
    }
    return result;
}
int SceneActions::unusedObjectSlot(const DirectorProgram &p, bool sprite, QSet<quint32> used) {
    if (sprite) {
        for (const auto &c : p.commands)
            if (const auto reference = spriteReference(c)) {
                if (*reference >= 30)
                    throw Error("A sprite slot is selected at launch; an unused slot cannot be "
                                "chosen automatically.");
                used << *reference;
            }
    } else {
        for (const auto &c : p.commands) {
            // A briefing row with an ordinary owner also writes its clones to slot zero.
            if (c.opcode == 0xc2)
                used << 0;
            const auto names = Directors::grammar()[c.opcode].operands;
            for (int i = 0; i < names.size(); ++i) {
                const bool firstSlot = i == 0 && (c.opcode == 7 || c.opcode == 0x1c || c.opcode == 0xa6);
                if (!firstSlot && !names[i].contains("actor_slot") && names[i] != "actor_selector")
                    continue;
                const auto reference = actorSlotWord(c, i);
                if ((reference & 0xffffff00U) == 0x08880000U)
                    throw Error("An actor slot is selected at launch. An unused slot cannot be chosen automatically.");
                used << reference;
            }
        }
    }
    const int limit = sprite ? 30 : 28;
    for (int slot = 0; slot < limit; ++slot)
        if (!used.contains(slot)) return slot;
    throw Error(sprite ? "All 30 sprite slots are in use." : "All 28 Actor slots are in use.");
}
DirectorProgram SceneActions::insert(const DirectorProgram &p, int before, quint32 kind,
                                     int ticks) {
    const auto points = positions(p);
    const auto point = std::find_if(points.begin(), points.end(),
                                    [before](const auto &v) { return v.command == before; });
    if (point == points.end() || !kinds().contains(kind))
        throw Error("Choose a supported action and insertion position.");
    if (kind == 0x2a && p.resourceClass() != 1 && p.resourceClass() != 8)
        throw Error("Create class Actor requires a fresh environment scene (class 1 or 8).");
    if ((kind == 0x76 || kind == 0x50 || kind == 0x3a || kind == 0x54) && p.resourceClass() != 4 &&
        p.resourceClass() != 5)
        throw Error("This action requires an image scene (class 4 or 5).");
    if (kind == 0x3a) {
        for (int i = 0; i < p.commands.size(); ++i) {
            if (p.commands[i].opcode == 0x3a)
                throw Error("The scene already constructs its image. Edit that action instead.");
            if (i < before && p.commands[i].opcode == 0x50)
                throw Error("Construct the image before its transitions.");
        }
    }
    if (kind == 0x50) {
        bool constructed = false;
        for (int i = 0; i < before; ++i)
            constructed |= p.commands[i].opcode == 0x3a;
        if (!constructed)
            throw Error("Insert Construct scene image before this transition.");
    }
    auto result = p;
    QVector<DirectorCommand> added;
    if(kind==SetStoryFlag){
        added << command(0x8e,{storyFlagTag,1});
    }else if(kind==PlaceSprite||kind==MoveSprite){
        const quint32 tag=kind==PlaceSprite?0x4c500000U:0x4c4d0000U;
        added<<command(0x8e,{tag,0})<<command(0x8e,{tag+0x10000U,0});
        if(kind==MoveSprite)added<<command(0x8e,{0x4c540000U,quint32(qBound(1,ticks,1800))});
    }else if(kind==WaitStoryFlag||kind==WaitSprite){
        if(!point->canWait)throw Error(point->waitReason);
        if(action_detail::counterStates(p)[before].arm>=0)throw Error("Place this trigger outside a timed wait.");
        added << command(0) << command(0x80000002) << command(0x80000000) << command(0x8f,{0,kind==WaitStoryFlag?1U:0U,kind==WaitStoryFlag?storyFlagTag:0x4c4d0000U});
    }else if (kind == 0x54) {
        if (!point->canWait)
            throw Error(point->waitReason);
        if (action_detail::counterStates(p)[before].arm >= 0)
            throw Error("Insert a completion wait outside the active counter span.");
        added << command(0) << command(0x80000002) << command(0x80000000) << command(0x54, {0, 0});
    } else if (kind == 0xbf || kind == Choice) {
        const auto state = action_detail::counterStates(p)[before];
        if (!state.known)
            throw Error(point->waitReason);
        if (state.arm >= 0)
            throw Error(
                "Insert dialogue outside an active shared timer; player input has no fixed duration.");
        QSet<quint32> used;
        for (const auto &c : p.commands) {
            if (c.opcode == 0xbf || c.opcode == 5 || c.opcode == 6)
                used << (c.operands[0] & 255);
            if (c.opcode == 0x10)
                used << (c.operands[2] & 255);
        }
        quint32 id = 0;
        while (id < 256 && used.contains(id))
            ++id;
        if (id == 256)
            throw Error("Every dialogue window ID is referenced; edit an existing window.");
        added << command(0xbf, {id, 5, 0, 0, 7, 160, 0, 1, 0, 1, 0, 0, 1}) << command(0)
              << command(0x80000002) << command(0x80000000);
        if (kind == Choice) {
            QSet<quint32> labels;
            // Include references as well as definitions so an unresolved reference
            // cannot accidentally acquire a new destination.
            for (const auto &c : p.commands)
                for (auto value : c.operands)
                    labels << value;
            quint32 next = 0x7000;
            auto label = [&] {
                while (labels.contains(next))
                    ++next;
                return next++;
            };
            const auto a = label(), b = label(), join = label();
            added << command(0x56) << command(0x25, {0, 1, 3}) << command(5, {id})
                  << command(0x59, {a}) << command(0x80000002) << command(0x25, {0, 255, 3})
                  << command(5, {id}) << command(0x59, {b}) << command(0x80000002)
                  << command(0x80000000) << command(0x80000005, {a}) << command(0x10, {0, 1, id})
                  << command(0x59, {join}) << command(0x80000005, {b}) << command(0x10, {0, 1, id})
                  << command(0x59, {join});
            if (!hasFollowingYieldBarrier(p, before))
                added << command(0x80000002) << command(0x80000000);
            added << command(0x80000005, {join});
        } else {
            added << command(0x10, {0, 2, id}) << command(6, {id}) << command(5, {id});
            added += waitForClosedWindow(id);
        }
    } else if (kind == 0xe || kind == 0xb5) {
        if (!point->canWait)
            throw Error(point->waitReason);
        if (ticks < 1)
            throw Error("A wait requires at least one update.");
        const auto state = action_detail::counterStates(p)[before];
        const qint64 target = state.target + ticks;
        if (target > 0x7fffffff)
            throw Error("The wait exceeds the counter range.");
        if (state.arm >= 0)
            action_detail::shiftGates(
                result, action_detail::remainingGates(p, before, state.target), ticks);
        else
            added << command(1);
        added << command(0) << command(0x80000002) << command(0x80000000)
              << command(kind, {2, quint32(target)});
        if (state.arm < 0)
            added << command(2);
    } else {
        quint32 slot = 0, facing = 0;
        for (int i = before - 1; i >= 0; --i) {
            const auto &c = p.commands[i];
            if ((c.opcode == 3 || c.opcode == 0x14 || c.opcode == 7 || c.opcode == 0x15 ||
                 c.opcode == 0x1c || c.opcode == 0x1d || c.opcode == 0x48 || c.opcode == 0x2a) &&
                c.operands[0] < 28) {
                slot = c.operands[0];
                break;
            }
        }
        for (int i = before - 1; i >= 0; --i) {
            const auto &c = p.commands[i];
            if ((c.opcode == 3 || c.opcode == 0x14 || c.opcode == 0x15) && c.operands[0] == slot) {
                const auto value = c.operands[c.opcode == 0x15 ? 2 : 3];
                if (value < 4) {
                    facing = value;
                    break;
                }
            }
        }
        quint32 spriteSlot = 0;
        for (int i = before - 1; i >= 0; --i) {
            if (const auto reference = spriteReference(p.commands[i])) {
                spriteSlot = *reference;
                break;
            }
        }
        QVector<quint32> operands;
        quint32 ribbonSlot = 0;
        for (int i = before - 1; i >= 0; --i)
            if (const auto reference = ribbonReference(p.commands[i])) {
                ribbonSlot = *reference;
                break;
            }
        switch (kind) {
        case 0x2c:
            operands = {0, 0, 1000, 1000, 30};
            break;
        case 0x3a:
            operands = {1, 0, 0, 0, 70, 70, 130, 8};
            break;
        case 0x50:
            operands = {0, 20, 4};
            break;
        case 0x76:
            operands = {quint32(-1), quint32(-1), 0, 0, 0, 0, 30};
            break;
        case 0x49: {
            QSet<quint32> used;
            for (const auto &c : p.commands) {
                if (c.opcode == 0x63 && c.operands[8] != quint32(-1) &&
                    (c.operands[7] & 0xffffff00U) == 0x08880000U)
                    throw Error("A path source is selected at launch; an unused slot cannot be "
                                "chosen automatically.");
                if (const auto reference = ribbonReference(c)) {
                    if (*reference >= 20)
                        throw Error("A path slot is selected at launch; an unused slot cannot be "
                                    "chosen automatically.");
                    used << *reference;
                }
            }
            ribbonSlot = 0;
            while (ribbonSlot < 20 && used.contains(ribbonSlot))
                ++ribbonSlot;
            if (ribbonSlot == 20)
                throw Error("All 20 path slots are referenced; edit an existing path action.");
            operands = {ribbonSlot, 3, 0, 100, quint32(-1), 3, 0, 0, 1};
            break;
        }
        case 0x4a:
            operands = {ribbonSlot, 100, quint32(-1)};
            break;
        case 0x4b:
            operands = {ribbonSlot, 1};
            break;
        case 0x46:
        case 0x63:
        case CreatePathSprite: {
            spriteSlot = unusedObjectSlot(p, true);
            operands = kind == 0x46
                           ? QVector<quint32>{spriteSlot, 30, 1, 2, 0, 0, 0, 100, 0}
                           : QVector<quint32>{spriteSlot,  30,          1,          0, 0, 0, 180,
                                              quint32(-1), quint32(-1), quint32(-1)};
            if (kind == CreatePathSprite) {
                operands[7] = 3;
                operands[8] = 0;
            }
            break;
        }
        case RotateSprite:
        case OrientSprite:
            operands = {spriteSlot, quint32(-1), quint32(-1), 0,           0,
                        0,          180,         quint32(-1), quint32(-1), 0};
            if (kind == OrientSprite) {
                operands[7] = 3;
                operands[8] = 0;
            }
            break;
        case 0x64:
            operands = {spriteSlot, quint32(-1), quint32(-1), 0};
            break;
        case 0x66:
            operands = {spriteSlot};
            break;
        case 0x13:
            operands = {slot};
            break;
        case 0x15:
            operands = {slot, facing, (facing + 1) % 4, 1, 30};
            break;
        case 0x1c:
            operands = {slot, 0};
            break;
        case 3:
            operands = {slot,           quint32(-1),    quint32(-1),    quint32(-1),
                        quint32(-1000), quint32(-1000), quint32(-1000), quint32(-1)};
            break;
        case 0x14:
        case 0x2a: {
            slot = unusedObjectSlot(p, false);
            operands = {slot, 1, 0, 0, 0, 0, 0, 0, 0};
            break;
        }
        case 7:
            operands = {slot, quint32(-1000), quint32(-1000), 0, 0, 30, 0};
            break;
        case 0x1b:
            operands = {30, 0, 0, 0, quint32(-1), 255};
            break;
        case 0x1d:
            operands = {slot, 100};
            break;
        case 0x48:
            operands = {slot, 255};
            break;
        case 0x35:
        case 0x36:
            operands = {0, 0, 0, 0, 0, 100000, 45000};
            for (int i = 0; i < before; ++i)
                if (p.commands[i].opcode == kind)
                    operands = p.commands[i].operands;
            break;
        }
        if (kind == 0x2a)
            added << command(0x14, operands) << command(0x2a, {slot, 2, 0, 0, 0, 2});
        else
            added << command(
                kind == RotateSprite || kind == CreatePathSprite || kind == OrientSprite ? 0x63
                                                                                         : kind,
                operands);
    }
    for (int i = 0; i < added.size(); ++i)
        result.commands.insert(before + i, added[i]);
    return DirectorProgram::decode(result.encode());
}
DirectorProgram SceneActions::setCompletion(const DirectorProgram &p, int index, bool wait) {
    const auto actions = inspect(p);
    const auto action = std::find_if(actions.begin(), actions.end(),
                                     [index](const auto &v) { return v.command == index; });
    if (action == actions.end() ||
        (p.commands[index].opcode != 7 && p.commands[index].opcode != 0x1b &&
         p.commands[index].opcode != 0x2c &&
         !(p.commands[index].opcode == 3 && p.commands[index].operands[0] < 28)))
        throw Error("Select an animation, movement, fade or camera pan action.");
    if (action->waitsForCompletion == wait)
        return p;
    const auto state = action_detail::counterStates(p)[index];
    if (!state.known || state.arm >= 0)
        throw Error("A completion wait requires a known position outside an active counter span.");
    auto result = p;
    if (!wait) {
        result.commands.remove(index + 1, action->commandCount - 1);
    } else {
        const auto points = positions(p);
        const auto point = std::find_if(points.begin(), points.end(),
                                        [index](const auto &v) { return v.command == index + 1; });
        if (point == points.end() || !point->canWait)
            throw Error("The following native control section is not a supported wait boundary.");
        QVector<DirectorCommand> added;
        const auto &c = p.commands[index];
        if (c.opcode == 0x2c) {
            const auto duration = c.operands[4];
            if (duration < 1 || duration > 65535)
                throw Error("Camera pan duration must be between 1 and 65535 updates.");
            added << command(1) << command(0) << command(0x80000002) << command(0x80000000)
                  << command(0xe, {2, duration}) << command(2);
        } else {
            added << command(0) << command(0x80000002) << command(0x80000000);
            added << (c.opcode == 7   ? command(0x11, {0, 0, c.operands[0]})
                      : c.opcode == 3 ? command(0x0f, {0, 0, c.operands[0]})
                                      : command(0x7f, {0, 0}));
        }
        for (int i = 0; i < added.size(); ++i)
            result.commands.insert(index + 1 + i, added[i]);
    }
    return DirectorProgram::decode(result.encode());
}
DirectorProgram SceneActions::move(const DirectorProgram &p, int index, int before) {
    const auto actions = inspect(p);
    const auto source = std::find_if(actions.begin(), actions.end(),
                                     [index](const auto &a) { return a.command == index; });
    const auto points = positions(p);
    const auto destination = std::find_if(points.begin(), points.end(),
                                          [before](const auto &v) { return v.command == before; });
    if (source == actions.end() || destination == points.end())
        throw Error("Select an action and a supported destination.");
    if (before >= index && before <= index + source->commandCount)
        return p;
    const auto choices = SceneActions::choices(p);
    // Only recognized choice boundaries may be crossed. Unknown native control remains intact.
    const int end = std::max(index + source->commandCount, before);
    for (int cursor = std::min(index, before); cursor < end;) {
        const auto next = std::find_if(actions.begin(), actions.end(),
                                       [cursor](const auto &a) { return a.command == cursor; });
        const bool choiceControl = std::any_of(
            choices.begin(), choices.end(), [cursor](const auto &v) { return v.control(cursor); });
        if (choiceControl) {
            ++cursor;
            continue;
        }
        if (next == actions.end())
            throw Error("This move crosses a separate native control section; edit that section in "
                        "Commands.");
        const auto opcode = p.commands[index].opcode, crossed = p.commands[cursor].opcode;
        if ((opcode == 0x3a && index < before && crossed == 0x50) ||
            (opcode == 0x50 && index > before && crossed == 0x3a))
            throw Error("Image construction must stay before its transitions.");
        cursor += next->commandCount;
    }
    auto result = remove(p, index);
    if (before > index)
        before -= source->commandCount;
    if (source->timing == SceneActionTiming::Counter ||
        source->timing == SceneActionTiming::SharedCounter) {
        const auto &field = source->fields.first();
        const auto &query = p.commands[index + field.commandOffset];
        const int duration = int(qint64(qint32(query.operands[1])) - field.bias);
        result = insert(result, before, query.opcode, duration);
        const int gate = result.commands[before].opcode == 1 ? before + 4 : before + 3;
        result.commands[gate].operands[0] = query.operands[0];
    } else {
        const auto remaining = positions(result);
        const auto point = std::find_if(remaining.begin(), remaining.end(),
                                        [before](const auto &v) { return v.command == before; });
        if (point == remaining.end())
            throw Error("Removing this action changes the destination's control boundary.");
        if (source->timing == SceneActionTiming::Completion &&
            (!point->canWait || action_detail::counterStates(result)[before].arm >= 0))
            throw Error(
                "A completion wait must remain outside an active counter span at a supported wait "
                "boundary.");
        for (int i = 0; i < source->commandCount; ++i)
            result.commands.insert(before + i, p.commands[index + i]);
    }
    return DirectorProgram::decode(result.encode());
}
DirectorProgram SceneActions::remove(const DirectorProgram &p, int index) {
    if (index < action_detail::setupEnd(p))
        throw Error("The scene's initial setup must remain before its actions.");
    for (const auto &a : inspect(p))
        if (a.command == index) {
            auto result = p;
            if (p.commands[index].opcode == 0xbf && a.timing != SceneActionTiming::Completion)
                throw Error(QString("This window has a separate control layout (command %1, %2 "
                                    "command(s)); use Commands (or CLI removeCommand in reverse "
                                    "index order) to remove it.")
                                .arg(index)
                                .arg(a.commandCount));
            if (a.timing == SceneActionTiming::Counter ||
                a.timing == SceneActionTiming::Completion) {
                const auto state = action_detail::counterStates(p)[index];
                if (!state.known || state.arm >= 0)
                    throw Error(QString("This action follows uncertain counter state (commands "
                                        "%1..%2); use Commands (or CLI removeCommand in reverse "
                                        "index order) to change its structure.")
                                    .arg(index)
                                    .arg(index + a.commandCount - 1));
            }
            if (a.timing == SceneActionTiming::SharedCounter) {
                const auto state = action_detail::counterStates(p)[index];
                const qint64 duration = qint32(p.commands[index + 3].operands[1]) - state.target;
                action_detail::shiftGates(
                    result, action_detail::remainingGates(p, index + 4, state.target + duration),
                    -duration);
            }
            // Operands can be scanner targets. Removing one must not silently change
            // unrelated native control flow; leave that unusual case in Commands.
            for (int i = index; i < index + a.commandCount; ++i)
                for (auto value : p.commands[i].operands)
                    if (value == 0x80000000 || value == 0x80000002 || value == 0x80000005)
                        throw Error("This action contains native scan markers; use Commands to "
                                    "edit its structure.");
            result.commands.remove(index, a.commandCount);
            return DirectorProgram::decode(result.encode());
        }
    throw Error("Select an action to remove.");
}
} // namespace lordly
