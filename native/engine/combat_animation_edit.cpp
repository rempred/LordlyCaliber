#include "engine/combat_animation_edit.h"
#include "engine/actor_art.h"
#include "engine/animation_transfer.h"
#include "engine/combat_weapon_layers.h"
#include "engine/sprite_colors.h"
#include <QJsonArray>
#include <QSet>
#include <algorithm>
namespace lordly {
QVector<NamedCombatAnimation> combatMotionTypes() {
    // Native reaction dispatch: accepted func_0021EBBC. Idle selection:
    // func_001F0E64. Return completion and battle-end stances: 2215D0/21840C.
    // Keep untraced slots explicit; sharing artwork does not prove their role.
    const QMap<int, QString> names{
        {0, "Idle"}, {1, "Idle variation 1"}, {2, "Idle variation 2"},
        {3, "Idle variation 3"}, {4, "Idle variation 4"}, {5, "Advance"},
        {8, "Battle-end stance"}, {11, "Return to formation"}, {12, "Finish returning"},
        {17, "Hit / recoil"}, {18, "Recover from hit"},
        {21, "Guard"}, {22, "Recover from guard"}, {23, "Dodge"}, {24, "Recover from dodge"},
        {25, "Special hit / recoil"}, {26, "Recover from special hit"}, {29, "Death"},
        {32, "Paralysis"}, {33, "Recover from paralysis"}, {34, "Sleep"}, {35, "Wake up"},
        {36, "Alternate battle-end stance"}, {38, "Petrification"}, {39, "Recover from petrification"}};
    const QMap<int, int> originalIds{{0, -1}, {5, -2}, {11, -3}, {17, -4}};
    QVector<NamedCombatAnimation> result;
    for (int pose = 0; pose < 40; ++pose)
        result << NamedCombatAnimation{names.value(pose, QString("Unidentified animation %1").arg(pose)),
                                        originalIds.value(pose, -100 - pose), pose, false};
    return result;
}
QMap<int, int> combatMotions() {
    QMap<int, int> result;
    for (const auto &motion : combatMotionTypes()) result[motion.action] = motion.pose;
    return result;
}
QMap<int, QString> combatMotionNames() {
    QMap<int, QString> result;
    for (const auto &motion : combatMotionTypes()) result[motion.action] = motion.name;
    return result;
}
namespace {
int owner(Project &p, int id) {
    const int n = u8(p.record(Table::Classes, id).bytes, 69);
    return n ? n : id;
}
bool linked(Project &p, int id) {
    const int n = owner(p, id);
    return n == 10 || n == 25 || n == 123;
}
ActorArt art(Project &p, CombatAnimationTarget t) {
    return ActorArt::loadBody(p.rom(), t.classId, owner(p, t.classId), t.flags >> 1, t.flags & 1,
                              p.bodyAnimationData());
}
AnimationDescriptor descriptor(Project &p, CombatAnimationTarget t) {
    const auto privateData = p.animationSequences()->find(t.classId, t.flags);
    return privateData ? *privateData
                       : AnimationDescriptor::load(
                             p.rom(), art(p, t).descriptorKey(),
                             p.combatArtwork()->previewEdits().value(art(p, t).descriptorKey()));
}
QMap<int, QString> actionNames(Project &project) {
    QMap<int, QString> names;
    for (const auto &v : AnimationOverrideImage::definition()["actions"].toArray()) {
        const auto r = v.toObject();
        names[r["id"].toInt()] = r["name"].toString();
    }
    const auto catalog=project.catalog()["ACTION_NAMES"].toObject();
    for(auto it=catalog.begin();it!=catalog.end();++it) names[it.key().toInt()]=it->toString();
    return names;
}
int companion(Project &p, CombatAnimationTarget t, int pose) {
    if (!linked(p, t.classId))
        return -1;
    return pose < 50 ? pose + 50
                     : p.animationSequences()
                           ->groups()
                           .value(t.classId * 4 + t.flags)
                           .pairedPoses.value(pose, -1);
}
int prepare(Project &p, CombatAnimationTarget t, bool keepCurrentBody = false) {
    p.loadCombatArtwork();
    p.loadAnimationRoutes();
    p.loadAnimationOverrides();
    auto sequences = *p.animationSequences();
    if (!sequences.find(t.classId, t.flags))
        sequences.create(t.classId, t.flags, *p.animationRoutes(),
                         p.combatArtwork()->previewEdits());
    p.setAnimationSequences(sequences.json());
    int pose = combatAnimationPose(p, t);
    if (t.action >= 0) {
        const auto bank = sequences.find(t.classId, t.flags)->poses();
        if (pose < 0 || pose >= bank.programs().size() || bank.effective(pose).records.isEmpty()) {
            if (keepCurrentBody)
                throw Error("This attack has no body sequence to keep. Choose a body track.");
            pose = 0;
        }
        pose = p.assignPrivateAttack(t.classId, t.flags, t.action, t.blocked, pose, true);
    }
    // Keep one-byte attack selectors available when a copied sequence needs
    // additional programs. Dependencies live beyond that reserved area.
    sequences = *p.animationSequences();
    const auto group = sequences.groups().value(t.classId * 4 + t.flags);
    auto d = *sequences.find(t.classId, t.flags);
    auto bank = d.poses();
    int start = group.reservedAttackStart;
    if (!start && bank.programs().size() < 256) {
        start = std::max(101, int(bank.programs().size()));
        while (bank.programs().size() < 256)
            bank.appendProgram(QByteArray(1, 0));
        d.setPoses(bank);
        sequences.setDescriptor(t.classId, t.flags, d);
        sequences.setPairedPoses(t.classId, t.flags, group.pairedPoses, start);
        p.setAnimationSequences(sequences.json());
    }
    return pose;
}
QString artworkName(const SpriteAsset &asset) {
    QStringList parts;
    for (const auto &key : {"class", "action", "view", "layer"})
        if (asset.provenance.value(key).isString())
            parts << asset.provenance.value(key).toString();
    parts << asset.name;
    return parts.join(" / ").left(240);
}
void finish(Project &p, CombatAnimationTarget t, AnimationDescriptor d, int pose,
            const QString &source) {
    auto sequences = *p.animationSequences();
    sequences.setDescriptor(t.classId, t.flags, d);
    sequences.setSourceName(t.classId, t.flags, pose, source);
    p.setAnimationSequences(sequences.json());
    p.validateAnimationAssignments();
}
void framePrograms(PoseBank &bank, int pose, const QVector<QPair<int, int>> &frames, bool loop) {
    QVector<int> states{pose};
    const int chunks = (frames.size() + 252) / 253;
    for (int n = 1; n < chunks; ++n)
        states << bank.appendProgram(QByteArray(1, 0));
    // Write tail first so forward references never select an empty placeholder.
    for (int n = chunks - 1; n >= 0; --n) {
        QVector<PoseRecord> records;
        for (int i = n * 253; i < std::min(int(frames.size()), (n + 1) * 253); ++i) {
            const auto [frame, ticks] = frames[i];
            records << PoseRecord{21, QByteArray(1, char(frame)) + QByteArray(1, char(frame >> 8)) +
                                          QByteArray(1, char(ticks))};
        }
        const int next = n + 1 < states.size() ? states[n + 1] : loop ? pose : -1;
        if (next == states[n])
            records << PoseRecord{4, QByteArray(1, 0)}; // Repeat this program in both native players.
        else if (next >= 0)
            records << PoseRecord{22, QByteArray(1, char(next)) + QByteArray(1, char(next >> 8))};
        else
            records << PoseRecord{0, {}};
        // The body loader scans the counted records of poses 38/88 for the
        // last two frame tokens, even past an end or jump. A single authored
        // drawing must refer back to itself. Keep its exact playback duration.
        if ((pose == 38 || pose == 88) && frames.size() == 1)
            records.append(PoseRecord(records.first()));
        bank.setProgram(states[n], PoseBank::encodeProgram(records));
    }
}
struct FrameTrack {
    QVector<int> states;
    int ending = 0;
    bool loop = false;
};
std::optional<FrameTrack> readFrameTrack(const PoseBank &bank, int pose) {
    FrameTrack track;
    QSet<int> visited;
    int state = pose;
    while (state >= 0 && state < bank.programs().size() && !visited.contains(state)) {
        visited.insert(state);
        track.states << state;
        const auto &rows = bank.effective(state).records;
        int i = 0;
        while (i < rows.size() && (rows[i].opcode == 1 || rows[i].opcode == 21)) ++i;
        track.ending = i;
        if (!i || i == rows.size()) return {};
        const auto &end = rows[i];
        // The body loader also reads a second marker after the playback ending for a single petrification frame.
        if (i + 1 != rows.size() && !((pose == 38 || pose == 88) && state == pose &&
                i == 1 && rows.size() == 3 && rows.last().opcode == rows.first().opcode &&
                rows.last().operands == rows.first().operands)) return {};
        if (end.opcode == 0) return track;
        if (end.opcode == 4 && u8(end.operands, 0) == 0 && state == pose) {
            track.loop = true;
            return track;
        }
        if (end.opcode != 22) return {};
        state = u8(end.operands, 0) + 256 * u8(end.operands, 1);
        if (state == pose) {
            track.loop = true;
            return track;
        }
    }
    return {};
}
void changeFrameEnding(PoseBank &bank, const FrameTrack &track, bool loop, QSet<int> shared) {
    if (track.loop == loop) return;
    const int first = track.states.first();
    const auto transfer = [](int dest) {
        return PoseRecord{22, QByteArray(1, char(dest)) + QByteArray(1, char(dest >> 8))};
    };
    int tail = track.states.last();
    if (track.states.size() > 1) {
        // A copied track can share its continuation with another pose. Detach the
        // shared suffix before changing its ending. Keep exclusive chunks in place.
        QSet<int> seen;
        for (const auto &program : bank.programs()) {
            for (const auto &r : program.records) {
                if (r.opcode != 5 && r.opcode != 15 && r.opcode != 22) continue;
                const int to = u8(r.operands, 0) + (r.opcode == 22 ? 256 * u8(r.operands, 1) : 0);
                if (seen.contains(to)) shared.insert(to);
                seen.insert(to);
            }
        }
        bool detach = false;
        int previous = first;
        for (int i = 1; i < track.states.size(); ++i) {
            int state = track.states[i];
            detach |= state < 256 || shared.contains(state) || bank.programs()[state].source.isEmpty() ||
                      bank.programs()[state - 1].source.isEmpty();
            if (detach) {
                state = bank.appendProgram(bank.effective(state).source);
                auto rows = bank.effective(previous).records;
                rows.last() = transfer(state);
                bank.setProgram(previous, PoseBank::encodeProgram(rows));
            }
            previous = state;
        }
        tail = previous;
    }
    auto rows = bank.effective(tail).records;
    PoseRecord ending{0, {}};
    if (loop) ending = tail == first ? PoseRecord{4, QByteArray(1, 0)} : transfer(first);
    rows[track.ending] = ending;
    bank.setProgram(tail, PoseBank::encodeProgram(rows));
}
int transparentFrame(AnimationDescriptor &d) {
    QImage image(1, 1, QImage::Format_RGBA8888);
    image.fill(Qt::transparent);
    const auto sprite = SpriteObject::fromImage(
        {1, 1, QByteArray(reinterpret_cast<const char *>(image.constBits()), 4)});
    const int art = d.appendSprite(sprite.source(), 0, d.controls()[3].left(512));
    QByteArray row(18, 0);
    put16(row, 0, 1);
    put16(row, 2, quint16(art));
    put16(row, 8, 1);
    put16(row, 10, 1);
    put16(row, 14, 1024);
    put16(row, 16, 1024);
    return d.appendFrame(row);
}
} // namespace
int combatAnimationPose(Project &p, CombatAnimationTarget t) {
    if (t.action < 0) {
        if (!combatMotions().contains(t.action))
            throw Error("Unknown combat animation");
        return combatMotions()[t.action];
    }
    return p.bodyAnimationData()->attackSelector(t.classId, owner(p, t.classId), t.action,
                                           t.blocked ? 2 : 0, t.flags);
}
QString combatAnimationName(Project &p, CombatAnimationTarget t) {
    return t.action < 0 ? combatMotionNames().value(t.action)
                        : actionNames(p).value(t.action, QString("Action %1").arg(t.action)) +
                              (t.blocked ? " — blocked" : "");
}
QVector<NamedCombatAnimation> namedCombatAnimations(Project &p, int id, int flags) {
    p.loadAnimationRoutes();
    p.loadAnimationOverrides();
    p.loadCombatArtwork();
    QVector<NamedCombatAnimation> out;
    const CombatAnimationTarget target{id, flags};
    const auto bank = descriptor(p, target).poses();
    const auto add = [&](int action, bool blocked) {
        const CombatAnimationTarget t{id, flags, action, blocked};
        const int pose = combatAnimationPose(p, t);
        if (pose < 0 || pose >= bank.programs().size())
            return;
        try {
            bank.validateEntry(pose);
            if (bank.effective(pose).records.isEmpty())
                return;
        } catch (const Error &) {
            return;
        }
        out << NamedCombatAnimation{combatAnimationName(p, t), action, pose, blocked};
    };
    for (const auto &motion : combatMotionTypes())
        add(motion.action, false);
    QSet<int> actions;
    const auto current = p.record(Table::Classes, id).bytes,
               base = p.record(Table::Classes, owner(p, id)).bytes;
    for (int n = 0; n < 3; ++n) {
        int action = u8(current, 55 + n * 2);
        if (action == 255)
            action = u8(base, 55 + n * 2);
        if (action != 255)
            actions.insert(action);
    }
    auto selectors = p.animationRoutes()->entry(id).selectors;
    if (u8(current, 69) != owner(p, id) || selectors.isEmpty())
        selectors = p.animationRoutes()->entry(owner(p, id)).selectors;
    for (int at = 0; at + 3 < selectors.size(); at += 4)
        actions.insert(u8(selectors, at));
    auto sorted = actions.values();
    std::sort(sorted.begin(), sorted.end());
    for (int action : sorted) {
        add(action, false);
        add(action, true);
    }
    return out;
}
std::optional<bool> combatFrameLoop(Project &p, int id, int flags, int pose) {
    p.loadAnimationRoutes();
    const auto *d = p.animationSequences()->find(id, flags);
    if (!d) return {};
    const auto bank = d->poses();
    const auto primary = readFrameTrack(bank, pose);
    if (!primary) return {};
    const int second = companion(p, {id, flags}, pose);
    if (linked(p, id)) {
        const auto companionTrack = readFrameTrack(bank, second);
        if (!companionTrack || companionTrack->loop != primary->loop) return {};
    }
    return primary->loop;
}
Project setCombatFrameLoop(Project p, int id, int flags, int pose, bool loop) {
    const auto current = combatFrameLoop(p, id, flags, pose);
    if (!current)
        throw Error("Choose a private frame sequence. Scripted sequences retain their native controls.");
    if (*current == loop) return p;
    auto sequences = *p.animationSequences();
    const auto &group = sequences.groups().constFind(id * 4 + flags).value();
    const auto names = group.sourceNames;
    QSet<int> shared;
    for (int state : group.pairedPoses) shared.insert(state);
    for (auto it = names.cbegin(); it != names.cend(); ++it) shared.insert(it.key());
    auto descriptor = *sequences.find(id, flags);
    auto bank = descriptor.poses();
    const int second = companion(p, {id, flags}, pose);
    for (int state : {pose, second}) {
        if (state < 0) continue;
        const auto track = *readFrameTrack(bank, state);
        changeFrameEnding(bank, track, loop, shared);
    }
    descriptor.setPoses(bank);
    sequences.setDescriptor(id, flags, descriptor);
    for (int state : {pose, second})
        if (names.contains(state)) sequences.setSourceName(id, flags, state, names[state]);
    p.setAnimationSequences(sequences.json());
    return p;
}
Project replaceCombatAnimation(Project p, CombatAnimationTarget t, const SpriteAsset &asset,
                               bool loop, bool dither) {
    asset.validate();
    if (asset.anchor.x() == -32768 || asset.anchor.y() == -32768)
        throw Error("Animation anchor cannot be represented in signed game coordinates");
    const int pose = prepare(p, t), secondary = companion(p, t, pose);
    if (linked(p, t.classId) && secondary < 0)
        throw Error("The destination is missing its linked body animation");
    auto d = *p.animationSequences()->find(t.classId, t.flags);
    QVector<QPair<int, int>> frames;
    const auto normalized = spriteToSrgb(asset);
    for (int i = 0; i < asset.frames.size(); ++i) {
        const auto rgba = normalized.composite(i);
        const auto sprite = SpriteObject::fromImage(
            {rgba.width(), rgba.height(),
             QByteArray(reinterpret_cast<const char *>(rgba.constBits()), rgba.sizeInBytes())},
            dither);
        const int index = d.appendSprite(sprite.source(), 0, d.controls()[3].left(512));
        QByteArray row(18, 0);
        put16(row, 0, 1);
        put16(row, 2, quint16(index));
        put16(row, 4, quint16(-asset.anchor.x()));
        put16(row, 6, quint16(-asset.anchor.y()));
        put16(row, 8, quint16(rgba.width()));
        put16(row, 10, quint16(rgba.height()));
        put16(row, 14, 1024);
        put16(row, 16, 1024);
        const int token = d.appendFrame(row);
        int ticks = std::max(1, asset.frames[i].ticks) * 2;
        while (ticks) {
            const int hold = std::min(ticks, 254);
            frames << qMakePair(token, hold);
            ticks -= hold;
        }
    }
    auto bank = d.poses();
    framePrograms(bank, pose, frames, loop);
    if (secondary >= 0) {
        const int empty = transparentFrame(d);
        auto holds = frames;
        for (auto &hold : holds)
            hold.first = empty;
        framePrograms(bank, secondary, holds, loop);
    }
    d.setPoses(bank);
    finish(p, t, d, pose, artworkName(asset));
    return p;
}
QVector<QPair<int, int>> buildWeaponFrames(Project &, AnimationDescriptor &, int,
                                           const CombatWeaponLayers &, bool);
Project importCombatWeaponLayers(Project p, CombatAnimationTarget t,
                                 const CombatWeaponLayers &input) {
    const int pose = prepare(p, t, !input.body);
    auto d = *p.animationSequences()->find(t.classId, t.flags);
    const auto frames = buildWeaponFrames(p, d, pose, input,
                                          p.animationRoutes()->entry(t.classId).equipmentChildArt);
    if (input.body) {
        const int secondary = companion(p, t, pose);
        if (linked(p, t.classId) && secondary < 0)
            throw Error("Missing linked body animation");
        auto bank = d.poses();
        framePrograms(bank, pose, frames, input.loop);
        if (secondary >= 0) {
            auto companionFrames = frames;
            const int empty = transparentFrame(d);
            for (auto &frame : companionFrames)
                frame.first = empty;
            framePrograms(bank, secondary, companionFrames, input.loop);
        }
        d.setPoses(bank);
    }
    auto routes = *p.animationRoutes();
    auto entry = routes.entry(t.classId);
    if (entry.equipmentArt >= 0) {
        entry.equipmentArt = -1;
        routes.setEntry(t.classId, entry);
        p.setAnimationRoutes(routes.json());
    }
    const auto previous =
        p.animationSequences()->groups().value(t.classId * 4 + t.flags).sourceNames.value(pose);
    finish(p, t, d, pose, input.body ? artworkName(*input.body) : previous);
    return p;
}
Project copyCombatAnimation(Project p, CombatAnimationTarget t, CombatAnimationTarget source) {
    p.loadAnimationRoutes();
    p.loadAnimationOverrides();
    p.loadCombatArtwork();
    const auto sourceArt = art(p, source);
    const auto sourceData = descriptor(p, source);
    const int sourcePose = combatAnimationPose(p, source),
              sourceCompanion = companion(p, source, sourcePose);
    const int pose = prepare(p, t), secondary = companion(p, t, pose);
    auto d = copyAnimationPose(p.rom(), *p.animationSequences()->find(t.classId, t.flags), pose,
                               sourceData, sourceArt, sourcePose, true);
    if (linked(p, t.classId)) {
        if (secondary < 0)
            throw Error("The destination is missing its linked body animation");
        if (sourceCompanion >= 0)
            d = copyAnimationPose(p.rom(), d, secondary, sourceData, sourceArt, sourceCompanion,
                                  true);
        else {
            auto bank = d.poses();
            const int empty = transparentFrame(d);
            framePrograms(bank, secondary, {{empty, 2}}, true);
            d.setPoses(bank);
        }
    } else if (sourceCompanion >= 0) {
        throw Error("This source has two linked body parts. Choose a class with a matching body "
                    "setup, or import frame artwork files.");
    }
    finish(p, t, d, pose,
           QString("%1 / sequence %2")
               .arg(p.record(Table::Classes, source.classId).name)
               .arg(sourcePose));
    return p;
}
} // namespace lordly
