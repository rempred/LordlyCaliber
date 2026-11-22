#include "engine/actor_art.h"
#include "engine/combat_animation_edit.h"
#include "engine/text.h"
#include <QJsonArray>
#include <QSet>

namespace lordly {
namespace {
// Follow the same state transitions as the body decoder. Layer IDs refer to
// sprite objects; equipment selects a child image inside its sprite object.
QJsonObject sequenceInfo(const ActorArt &art, int flags, int requested,
                         const QMap<int, QByteArray> &edits, const QMap<int, QString> &names) {
    QJsonObject info{{"sequence", requested}};
    const auto &routes = art.bodyAnimations()->routes();
    const bool fixed = routes.entry(art.sourceClass()).fixedPose;
    const auto resolve = [&](int state) {
        return fixed && !routes.registeredPose(art.sourceClass(), art.ownerClass(), flags, state)
                   ? (state < 50 ? 0 : 50)
                   : state;
    };
    try {
        int state = resolve(requested), cursor = 0;
        const auto &programs = art.poses();
        auto physical = [&](int index) {
            while (index >= 0 && index < programs.size() && programs[index].source.isEmpty())
                ++index;
            if (index < 0 || index >= programs.size())
                throw Error("Sequence has no program in this bank");
            return index;
        };
        const int first = physical(state);
        info["program"] = first;
        info["importedFrom"] = names.value(state, names.value(first));
        QSet<quint64> visited;
        QSet<int> tokens;
        while (true) {
            state = resolve(state);
            const int program = physical(state);
            const auto &records = programs[program].records;
            const quint64 key = (quint64(state) << 32) | quint32(cursor);
            if (cursor >= records.size() || visited.contains(key))
                break;
            visited.insert(key);
            const auto &r = records[cursor++];
            if (r.opcode == 1 || r.opcode == 21)
                tokens.insert(u8(r.operands, 0) + (r.opcode == 21 ? 256 * u8(r.operands, 1) : 0));
            else if (r.opcode == 4)
                cursor = u8(r.operands, 0);
            else if (r.opcode == 5 || r.opcode == 22) {
                state = u8(r.operands, 0) + (r.opcode == 22 ? 256 * u8(r.operands, 1) : 0);
                cursor = 0;
            }
        }
        bool rom = false, project = false;
        for (int token : tokens)
            for (const auto &layer : art.bodyFrameLayers(token)) {
                if (edits.contains(layer.art))
                    project = true;
                else
                    rom = true;
            }
        info["artwork"] = rom && project ? "ROM + project sprites"
                          : project      ? "Project sprites"
                          : rom          ? "Source ROM sprites"
                                         : "No sprites drawn";
    } catch (const Error &e) {
        info["artwork"] = "Unavailable";
        info["detail"] = QString::fromUtf8(e.what());
    }
    return info;
}
} // namespace
QJsonArray combatAssignments(Project &p, int id, int flags) {
    if (id < 1 || id >= p.records(Table::Classes).size() || flags < 0 || flags > 3)
        throw Error("Choose an existing combat class, side and artwork variant");
    p.loadAnimationRoutes();
    p.loadAnimationOverrides();
    p.loadCombatArtwork();
    const auto data = p.bodyAnimationData();
    const int owner = data->classes().initialCurrentClass(id);
    const auto record = p.record(Table::Classes, id).bytes;
    const auto base = p.record(Table::Classes, owner).bytes;
    const int bankClass = u8(record, 69) == owner ? id : owner;
    const auto &groups = p.animationSequences()->groups();
    const auto group = groups.constFind(bankClass * 4 + flags);
    const auto art = ActorArt::loadBody(p.rom(), id, owner, flags >> 1, flags & 1, data);
    const auto sourceRoutes = AnimationRoutes::load(p.rom());
    const auto sourceClasses = ClassData::loadRetail(p.rom());
    QStringList bankUsers;
    for (int cls = 1; cls < sourceClasses.entries().size() && cls < sourceRoutes.rowCount();
         ++cls) {
        if (sourceRoutes.row(cls)[flags] == art.bodyHandle()) {
            const auto name = decodeText(sourceClasses.entries()[cls].name);
            if (!name.isEmpty() && !bankUsers.contains(name))
                bankUsers << name;
        }
    }
    const auto edits = group != groups.cend()
                           ? group->descriptor.artwork()
                           : p.combatArtwork()->previewEdits().value(art.descriptorKey());
    const auto sourceNames = group != groups.cend() ? group->sourceNames : QMap<int, QString>{};
    QMap<int, QJsonObject> sequences;
    auto describe = [&](int pose) {
        if (!sequences.contains(pose)) {
            auto info = sequenceInfo(art, flags, pose, edits, sourceNames);
            if (owner == 10 || owner == 25 || owner == 123) {
                const int companion =
                    pose < 50 ? pose + 50 : data->routes().privatePose(id, owner, flags, pose);
                if (companion >= 0)
                    info["companion"] = sequenceInfo(art, flags, companion, edits, sourceNames);
            }
            info["baseHandle"] = art.bodyHandle();
            info["sourceClasses"] = QJsonArray::fromStringList(bankUsers);
            sequences.insert(pose, info);
        }
        return sequences.value(pose);
    };
    QMap<int, QStringList> rows;
    const QStringList positions{"Front", "Middle", "Rear"};
    for (int n = 0; n < 3; ++n) {
        int action = u8(record, 55 + 2 * n);
        if (action == 255)
            action = u8(base, 55 + 2 * n);
        if (action != 255)
            rows[action] << positions[n];
    }
    QMap<int, QString> attacks;
    for (const auto &entry : AnimationOverrideImage::definition()["actions"].toArray()) {
        const auto row = entry.toObject();
        attacks[row["id"].toInt()] = row["name"].toString();
    }
    const auto catalog = p.catalog()["ACTION_NAMES"].toObject();
    for (auto it = catalog.begin(); it != catalog.end(); ++it)
        attacks[it.key().toInt()] = it->toString();
    QSet<int> configured;
    auto selectors = p.animationRoutes()->entry(bankClass).selectors;
    if (selectors.isEmpty())
        selectors = p.animationRoutes()->entry(owner).selectors;
    for (int at = 0; at + 3 < selectors.size(); at += 4)
        configured.insert(u8(selectors, at));
    for (const auto &entry : p.animationOverrides()->entries()) {
        const auto row = entry.toObject();
        if (row["classId"].toInt() == id)
            configured.insert(row["actionId"].toInt());
    }
    for (int key : rows.keys())
        configured.insert(key);
    for (int key : configured)
        if (!attacks.contains(key))
            attacks[key] = QString("Action %1").arg(key);
    QJsonArray result;
    for (auto it = attacks.cbegin(); it != attacks.cend(); ++it) {
        if (it.key() < 0 || it.key() > 254)
            continue;
        for (int mode = 0; mode < 3; ++mode) {
            auto row = describe(data->attackSelector(id, owner, it.key(), mode, flags));
            row["attack"] = it.key();
            row["name"] = it.value();
            row["mode"] = mode;
            row["formation"] = QJsonArray::fromStringList(rows.value(it.key()));
            row["classAction"] = configured.contains(it.key());
            result << row;
        }
    }
    for (const auto &motion : combatMotionTypes()) {
        auto row = describe(motion.pose);
        row["motion"] = motion.pose;
        row["name"] = motion.name;
        result << row;
    }
    return result;
}
} // namespace lordly
