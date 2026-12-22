#include "engine/scene_actors.h"
#include "engine/class_data.h"
#include "game/director/actor_body.h"
#include "game/director/actor_roster.h"
#include <bit>
#include <cmath>
#include <cstring>
namespace lordly {
namespace {
float coordinate(quint32 word) {
    return float(qint32(word)) / 1000.f;
}
QByteArray cutsceneResource(const Rom &rom, quint32 key) {
    const quint64 at = 0x594280ULL + key;
    if (!key || at + 4 > quint64(rom.bytes().size()))
        throw Error("Cutscene path resource lies outside the ROM");
    const auto size = u32(rom.bytes(), at);
    if (size > 0x200000 || at + 4 + size > quint64(rom.bytes().size()))
        throw Error("Cutscene path resource exceeds its allocation");
    return rom.bytes().mid(at + 4, size);
}
// Exact portable transcription of func_002A1860 (natural cubic spline moments).
void solveCubicSpline(const QVector<float> &x, const QVector<float> &y, QVector<float> &z) {
    const int n = x.size();
    z.fill(0.0f, n);
    if (n < 3)
        return;
    QVector<double> h(n - 1, 0.0), b(n - 1, 0.0);
    for (int i = 0; i < n - 1; ++i) {
        h[i] = double(x[i + 1] - x[i]);
        b[i] = double(y[i + 1] - y[i]) / h[i];
    }
    z[1] = float(b[1] - b[0] - h[0] * double(z[0]));
    b[0] = double(2.0f * (x[2] - x[0]));
    for (int i = 1; i < n - 2; ++i) {
        const double t = h[i] / b[i - 1];
        z[i + 1] = float(b[i + 1] - b[i] - double(z[i]) * t);
        b[i] = double(2.0f * (x[i + 2] - x[i])) - h[i] * t;
    }
    z[n - 2] = float(double(z[n - 2]) - h[n - 2] * double(z[n - 1]));
    for (int i = n - 2; i > 0; --i)
        z[i] = float((double(z[i]) - h[i] * double(z[i + 1])) / b[i - 1]);
}
// Exact portable transcription of func_002A1AA4 (cubic spline evaluation).
float evalCubicSpline(float t, const QVector<float> &x, const QVector<float> &y,
                      const QVector<float> &m) {
    int lo = 0, hi = x.size() - 1;
    while (lo < hi) {
        const int mid = (lo + hi) / 2;
        if (x[mid] < t)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (lo > 0)
        --lo;
    const float d = t - x[lo];
    const float b = m[lo + 1];
    const float a = m[lo];
    const float h = x[lo + 1] - x[lo];
    return (((b - a) * d / h + a * 3.0f) * d + ((y[lo + 1] - y[lo]) / h - (a + a + b) * h)) * d +
           y[lo];
}
} // namespace
SceneActors::SceneActors(const Rom &rom, int mode, quint8 presentation,
                         ActorInstance::Height height, BodyAnimationData::Pointer data)
    : rom_(rom), bodyData_(std::move(data)), mode_(mode), presentation_(presentation), height_(std::move(height)),
      constants_(actorMotionConstants(rom)) {
    if (mode < 0 || mode > 2)
        throw Error("Actor scene mode is unknown");
}
void SceneActors::checkSlot(int slot) {
    if (slot < 0 || slot >= 28)
        throw Error("Actor slot is outside 0..27");
}
void SceneActors::setMode(int mode) {
    if (mode < 0 || mode > 2)
        throw Error("Actor scene mode is outside 0..2");
    mode_ = mode;
}
const std::optional<ActorInstance> &SceneActors::actor(int slot) const {
    checkSlot(slot);
    return actors_[slot];
}
qint32 SceneActors::dialoguePortrait(int slot) const {
    const auto &owner = actor(slot);
    if (!owner)
        return -1;
    const auto record = owner->record();
    const int identity = u8(record, 0x147);
    if (identity != 255) {
        const auto value = u32(bodyRow(identity), 0x48);
        const int portrait = value ? qint16(value) : -1;
        if (portrait <= 0) return portrait;
        const auto placement = bodyData_ ? std::nullopt : ClassPlacement::read(rom_);
        const bool expanded = bodyData_ ? bodyData_->classes().entries().size() > 165
                                        : placement && placement->layout.hasClassDialoguePortraits();
        return expanded ? portrait | 256 : portrait;
    }
    return automaticBankPortrait(rom_, int(u32(record, 0xe8)), int(u8(record, 0x146)));
}
qint32 SceneActors::automaticBankPortrait(const Rom &rom, int bank, int variant) {
    if (bank < 1 || variant < 0)
        return 0;
    rom.requireSupported();
    if (rom.revision())
        throw Error("Automatic Actor portraits currently require US revision zero");
    // ROM29FF74 uses raw loader8009DBB8, not the decompression loader. Preserve
    // that distinction even where stored bytes resemble a compressed resource.
    constexpr qsizetype at = 0x594280 + 0x1a8e7ae;
    const quint32 size = u32(rom.bytes(), at);
    if (!size || size > 65536 || quint64(at) + 4 + size > quint64(rom.bytes().size()))
        throw Error("Actor portrait resource exceeds its envelope");
    const auto table = rom.bytes().mid(at + 4, size);
    const quint32 zeroBased = quint32(bank - 1);
    for (qsizetype i = 0; i + 1 < table.size(); i += 2) {
        const auto offset = u16(table, i);
        if (offset == 0xffff)
            return 0;
        if (quint32(i / 2) == zeroBased) {
            const qsizetype entry = (quint32(offset) + quint32(variant)) * 2;
            if (entry + 2 > table.size())
                throw Error("Native automatic portrait lookup exceeds its resource; choose an "
                            "explicit dialogue portrait");
            return qint16(u16(table, entry));
        }
    }
    throw Error("Actor portrait directory has no bounded terminator");
}
const LordlyActorMotion &SceneActors::motion(int slot) const {
    checkSlot(slot);
    return motions_[slot];
}
void SceneActors::supplyActor(int slot, const QByteArray &record) {
    checkSlot(slot);
    actors_[slot] = ActorInstance(rom_, record, bodyData_);
}
void SceneActors::supplyMotion(int slot, const LordlyActorMotion &motion) {
    checkSlot(slot);
    motions_[slot] = motion;
}
const ActorHeightJob &SceneActors::heightJob(int slot) const {
    checkSlot(slot);
    return heights_[slot];
}
void SceneActors::supplyHeightJob(int slot, ActorHeightJob job) {
    checkSlot(slot);
    heights_[slot] = std::move(job);
}
void SceneActors::supplyBindingInputs(ActorBindingInputs inputs) {
    for (const auto &row : inputs.rows)
        if (row.size() != 248)
            throw Error("Actor binding requires twenty complete 248-byte caller rows");
    for (int i = 0; i < 20; ++i)
        bodyRows_[i] = inputs.rows[i];
    binding_ = std::move(inputs);
}
void SceneActors::supplyBodyRows(const QVector<QByteArray> &rows) {
    if (rows.size() > 28)
        throw Error("Body context exceeds 28 actor identities");
    for (const auto &row : rows)
        if (row.size() != 248)
            throw Error("Body context requires complete 248-byte rows");
    for (int i = 0; i < 28; ++i)
        bodyRows_[i] = i < rows.size() ? rows[i] : QByteArray{};
}
void SceneActors::supplyMemberGender(bool deployed, int member, int gender) {
    if (member < 0 || member >= 100 || gender < 0 || gender > 255)
        throw Error("Actor profile needs a valid character row and gender byte");
    memberGenders_[deployed ? 1 : 0].insert(member, gender);
}
const QByteArray &SceneActors::bodyRow(int identity) const {
    if (identity < 0 || identity >= 28 || bodyRows_[identity].size() != 248)
        throw Error("Body command requires its caller appearance row");
    return bodyRows_[identity];
}
quint16 SceneActors::bodyEquipment(int slot) const {
    const auto &instance = actor(slot);
    if (!instance || !instance->pose().art().isBody())
        throw Error("Equipment appearance requires an occupied body Actor");
    const int identity = u8(instance->record(), 0x147);
    if (capturedBodyPreview_ && (identity >= 28 || bodyRows_[identity].isEmpty()))
        return instance->pose().art().defaultAppearance(rom_).equipment;
    const auto &row = bodyRow(identity);
    uint16_t carried[4], equipment;
    for (int i = 0; i < 4; ++i)
        carried[i] = u16(row, 0x36 + i * 2);
    const auto itemData = bodyData_ ? bodyData_->items(rom_) : ItemData::load(rom_);
    const auto items = itemData.recordsWithPrefix();
    if (lordly_body_equipment(reinterpret_cast<const uint8_t *>(items.constData()),
                              int(itemData.entries().size()), carried, &equipment))
        throw Error("Body appearance item exceeds the current item table");
    return equipment;
}
int SceneActors::classification(const QByteArray &record) const {
    const int identity = u8(record, 0x147);
    if (identity == 255)
        return 0;
    if (capturedBodyPreview_ && u8(record, 0x13d) && (identity >= 28 || bodyRows_[identity].isEmpty())) {
        const auto owner = u32(record, 0xec);
        return owner == 10 || owner == 25 || owner == 123 ? (u8(record, 0x149) == 1 ? 2 : 1) : 0;
    }
    const auto &row = bodyRow(identity);
    return lordly_body_classification(reinterpret_cast<const uint8_t *>(row.constData()),
                                      u8(record, 0x149));
}
void SceneActors::configureLinkedPose(ActorInstance &actor) const {
    if (!actor.pose().actor().decoder_mode)
        return;
    const auto record = actor.record();
    const int identity = u8(record, 0x147);
    if (capturedBodyPreview_ && (identity >= 28 || bodyRows_[identity].isEmpty())) {
        // Drawing/ordinary pose controls do not need an external army object.
        // A linked sound control still stops if it actually consumes that owner.
        actor.pose().setLinkedObjectKnownAbsent(false);
        return;
    }
    const auto &row = bodyRow(identity);
    const int member = u8(record, 0x149);
    if (member >= 3)
        throw Error("Body pose linked-object selector exceeds its three entries");
    const auto object = u32(row, member * 4);
    if (object)
        actor.pose().setLinkedAudioContext(
            {object, qint32(u32(row, 0x48)), qint32(u32(row, 0x4c))});
    else
        actor.pose().setLinkedObjectKnownAbsent(true);
}
void SceneActors::selectBody(const LordlyActorBodySelection &selection) {
    auto next = *this;
    next.registrations_.clear();
    next.selectBodyInternal(selection);
    *this = std::move(next);
}
void SceneActors::selectBodyInternal(const LordlyActorBodySelection &s) {
    if (s.slot == -1)
        return;
    checkSlot(s.slot);
    if (!actors_[s.slot])
        return;
    if (actors_[s.slot]->pose().suspended())
        throw Error("Finish the actor's pose invocation before changing its body");
    auto record = actors_[s.slot]->record();
    LordlyActorRecord raw;
    std::memcpy(raw.bytes, record.constData(), sizeof(raw.bytes));
    int advance = 0;
    auto effective = s;
    int kind = classification(record);
    if (kind == 2) {
        const int state = s.state == -1 ? qint16(u16(record, 0x138)) : s.state;
        if (state >= 50) {
            const int source = s.source == -1 ? qint32(u32(record, 0xe8)) : s.source,
                      owner = s.owner == -1 ? qint32(u32(record, 0xec)) : s.owner,
                      a = s.flag_a == -1 ? u8(record, 0x146) : s.flag_a,
                      b = s.flag_b == -1 ? qint16(u16(record, 0x13a)) : s.flag_b;
            const auto data = bodyData_ ? bodyData_ : BodyAnimationData::load(rom_);
            effective.state = data->routes().privatePose(source, owner, a * 2 + b, state);
            if (effective.state < 0) return;
            kind = 0; // The mapped state already includes secondary selection.
        }
    }
    if (lordly_actor_body_select(&raw, &effective, kind, &advance) != LORDLY_ACTOR_OK)
        throw Error("Invalid body selection");
    if (!advance)
        return;
    const int flagB = s.flag_b == -1 ? qint16(u16(record, 0x13a)) : s.flag_b;
    if (flagB < 0 || flagB > 1)
        throw Error("Body registration flag exceeds 0..1");
    record = QByteArray(reinterpret_cast<const char *>(raw.bytes), sizeof(raw.bytes));
    int identity = u8(record, 0x147);
    if (!s.keep_identity && identity == 255) {
        std::array<bool, 28> used{};
        for (const auto &a : actors_)
            if (a) {
                const int id = u8(a->record(), 0x147);
                if (id < 28)
                    used[id] = true;
            }
        identity = 0;
        while (identity < 28 && used[identity])
            ++identity;
        if (identity == 28)
            throw Error("No free body appearance identity");
        // This identity belongs to a newly created body. Populate the full 248-byte
        // synthesized appearance row from ClassData so dialoguePortrait(), 0x90/0xA1,
        // and 0x92/0x95 resolve cleanly without a gameplay capture file.
        if (newBodyAppearance_ && bodyRows_[identity].isEmpty())
            bodyRows_[identity] = QByteArray(248, 0);
        bodyRow(identity); // Validate before replacing appearance fields.
        put8(record, 0x147, quint8(identity));
        put8(record, 0x148, 1);
        const auto classes = bodyData_ ? bodyData_->classes() : ClassData::load(rom_);
        QByteArray records;
        for (const auto &entry : classes.entries())
            records += entry.record;
        const qint32 srcClass = qint32(u32(record, 0xe8));
        const qint32 ownClass = qint32(u32(record, 0xec));
        uint16_t appearance[4];
        if (lordly_body_appearance(reinterpret_cast<const uint8_t *>(records.constData()),
                                   int(classes.entries().size()), srcClass, ownClass, appearance))
            throw Error("Body appearance class exceeds the current class table");
        if (newBodyAppearance_ && u32(bodyRows_[identity], 0x48) == 0) {
            put8(bodyRows_[identity], 0x34, 50); // Default neutral alignment.
            put32(bodyRows_[identity], 0x40, 0x00000100U);
            put32(bodyRows_[identity], 0x48, quint32(srcClass));
            put32(bodyRows_[identity], 0x4c, quint32(ownClass));
            put8(bodyRows_[identity], 0xf6, quint8(identity));
        }
        for (int i = 0; i < 4; ++i)
            put16(bodyRows_[identity], 0x36 + i * 2, appearance[i]);
    }
    const auto &row = bodyRow(identity);
    uint16_t appearance[4], equipment;
    for (int i = 0; i < 4; ++i)
        appearance[i] = u16(row, 0x36 + i * 2);
    const auto itemData = bodyData_ ? bodyData_->items(rom_) : ItemData::load(rom_);
    const auto items = itemData.recordsWithPrefix();
    if (lordly_body_equipment(reinterpret_cast<const uint8_t *>(items.constData()),
                              int(itemData.entries().size()), appearance, &equipment))
        throw Error("Body appearance item exceeds the current item table");
    ActorInstance replacement(rom_, record, bodyData_);
    configureLinkedPose(replacement);
    const auto &p = replacement.pose().actor();
    const auto data = bodyData_ ? bodyData_ : BodyAnimationData::load(rom_);
    registrations_ << BodyRegistration{s.slot,   p.bank,
                                       p.owner,  p.variant,
                                       p.flag_b, data->routes().equipmentArt(p.bank, equipment)};
    if (replacement.pose().advance() != LORDLY_POSE_OK)
        throw Error(replacement.pose().error());
    actors_[s.slot] = std::move(replacement);
    if (classification(actors_[s.slot]->record()) == 1) {
        for (int i = 0; i < 28; ++i) {
            if (!actors_[i])
                continue;
            const auto candidate = actors_[i]->record();
            if (u8(candidate, 0x147) == identity && classification(candidate) == 2) {
                auto linked = s;
                linked.slot = i;
                selectBodyInternal(linked);
            }
        }
    }
}
void SceneActors::vacate(int slot) {
    checkSlot(slot);
    actors_[slot].reset();
    sampledPaths_[slot] = {};
}
void SceneActors::bindMember(int destination, int member) {
    // func_002AD434 narrows the destination before indexing the scene.
    destination &= 255;
    checkSlot(destination);
    if (member < 0 || member >= 5 || !binding_ || !binding_->unitMembersKnown)
        throw Error("Unit-member binding requires the current unit and complete caller rows");
    int ordinal = -1;
    for (int i = 0; i < 20; ++i) {
        const auto &row = bodyRow(i);
        if ((u32(row, 0x40) & 0x100) && u8(row, 0xf6) == binding_->unitMembers[member] &&
            u32(row, 0x48)) {
            ordinal = i;
            break;
        }
    }
    bindRow(destination, ordinal);
}
void SceneActors::bindRow(int destination, int ordinal) {
    destination &= 255;
    checkSlot(destination);
    if (ordinal < 0) return;
    for (int from = 0; from < 28; ++from) {
        if (!actors_[from] || u8(actors_[from]->record(), 0x147) != ordinal)
            continue;
        std::swap(actors_[from], actors_[destination]);
        actors_[destination]->setSlot(destination);
        if (actors_[from])
            actors_[from]->setSlot(from);
        return;
    }
}
bool SceneActors::service(quint32 opcode, const QVector<quint32> &args, int &value) {
    if (opcode == 0x22) {
        // ROM 2A1610: only the middle float reaches Actor +12C. The other
        // converted payloads are unused. Full-word -1 alone selects all slots.
        if (args.size() != 4) throw Error("Actor yaw command requires four operands");
        const bool all = args[0] == 0xffffffffU;
        const int first = all ? 0 : qint16(args[0]), end = all ? 28 : qint16(args[0] + 1U);
        if (first >= end) return true;
        checkSlot(first); checkSlot(end - 1);
        for (int slot = first; slot < end; ++slot)
            if (actors_[slot]) actors_[slot]->setYawOffset(coordinate(args[2]));
        return true;
    }
    if (opcode == 0x9c) {
        // ROM 2B20C4 (func_002B20C4): toggles bit 0 of actor +0x145 (slot -1 = all occupied).
        if (args.size() != 2)
            throw Error("Actor ground-height toggle requires two operands");
        const bool all = args[0] == 0xffffffffU;
        const int first = all ? 0 : qint32(args[0]);
        checkSlot(first);
        const int end = all ? 28 : first + 1;
        for (int slot = first; slot < end; ++slot)
            if (actors_[slot])
                actors_[slot]->setGroundHeightEnabled(qint32(args[1]));
        return true;
    }
    if (opcode == 0x26) {
        // ROM 2A3BC0 (func_002a3bc0): samples a linear or cubic spline path from 0x019A856A.
        if (args.size() != 4)
            throw Error("Actor sampled catalog path requires four operands");
        startSampledPath(qint32(args[0]), qint32(args[1]), qint32(args[2]), qint32(args[3]));
        return true;
    }
    if (opcode == 0x27) {
        // ROM 2A3EFC (func_002a3efc): returns 1 while sampled path slot is active, 0 otherwise.
        if (args.size() != 3)
            throw Error("Sampled path query requires three operands");
        const int slot = qint32(args[2]);
        checkSlot(slot);
        value = sampledPaths_[slot].active() ? 1 : 0;
        return true;
    }
    if (opcode == 0x9d) {
        if (args.size() != 2)
            throw Error("Actor height reset requires two operands");
        const bool all = args[0] == 0xffffffffU;
        const int first = all ? 0 : qint32(args[0]);
        checkSlot(first);
        const int end = all ? 28 : first + 1;
        for (int slot = first; slot < end; ++slot)
            if (actors_[slot])
                actors_[slot]->resetHeight(qint32(args[1]));
        return true;
    }
    if (opcode == 0x69) {
        if (args.size() != 3) throw Error("Actor secondary-height command is truncated");
        const int slot = qint32(args[0]);
        checkSlot(slot);
        if (actors_[slot]) actors_[slot]->setSecondaryHeight(coordinate(args[1]), args[2] != 0);
        return true;
    }
    if (opcode == 0xa1 || opcode == 0x90) {
        // US Rev 0 func_002ABF64 and func_002AC700 both read the third operand.
        if (args.size() != 3)
            throw Error("Actor query is truncated");
        const auto &instance = actor(qint32(args[2]));
        value = opcode == 0x90 ? -1 : 0;
        if (!instance)
            return true;
        const int index = u8(instance->record(), 0x147);
        if (opcode == 0xa1 && index == 255)
            return true;
        if (index >= bodyRows_.size() || bodyRows_[index].size() != 248)
            throw Error(
                QString(
                    "Actor profile needs the invocation's actor input row for slot %1 (index %2)")
                    .arg(args[2])
                    .arg(index));
        const auto &row = bodyRow(index);
        const bool deployed = (u32(row, 0x40) & 0x100) != 0;
        if (opcode == 0xa1) {
            value = deployed ? 2 : 1;
            return true;
        }
        const int art = qint32(u32(row, 0x48));
        if (!art)
            return true;
        // Later duplicate keys win. A proven override also determines the answer
        // when the launch did not capture the ordinary member's gender byte.
        std::optional<int> override;
        for (int at = 0x2868f0; at < 0x2868f0 + 46; at += 2) {
            const int key = u8(rom_.bytes(), at + 1);
            if (key == 255)
                break;
            if (key == art)
                override = u8(rom_.bytes(), at);
        }
        const int member = u8(row, 0xf6);
        if (override)
            value = *override;
        else {
            const auto &members = memberGenders_[deployed ? 1 : 0];
            if (!members.contains(member))
                throw Error(
                    QString("Actor profile for slot %1 needs gender from %2 character row %3")
                        .arg(args[2])
                        .arg(deployed ? "deployed" : "persistent")
                        .arg(member));
            value = 3 * members.value(member) + std::min<int>(u8(row, 0x34), 98) / 33;
        }
        return true;
    }
    if (opcode == 0x13) {
        if (args.size() != 1)
            throw Error("Actor release requires one selector");
        // ROM 2A05EC: the exact full-word -1 selects all Actors. Parallel jobs
        // have independent lifetimes and are deliberately retained.
        if (args[0] == 0xffffffffU) {
            for (auto &actor : actors_)
                actor.reset();
        } else
            vacate(qint32(args[0]));
        return true;
    }
    if (opcode == 0x45 || opcode == 0xab) {
        if (args.size() != 2)
            throw Error("Actor roster materialization requires two operands");
        materializeRoster(qint32(args[0]), qint32(args[1]), opcode == 0xab);
        return true;
    }
    if (opcode == 0x1c) {
        if (args.size() != 2)
            throw Error("Actor channel assignment is truncated");
        if (mode_ != 0)
            return true;
        const bool all = args[0] == 0xffffffffU;
        const int first = all ? 0 : qint16(args[0]), end = all ? 28 : qint16(args[0] + 1U);
        if (first >= end)
            return true;
        checkSlot(first);
        checkSlot(end - 1);
        for (int slot = first; slot < end; ++slot)
            if (actors_[slot])
                actors_[slot]->setChannel(quint8(args[1]));
        return true;
    }
    if (opcode == 0x7c) {
        if (args.size() != 1)
            throw Error("Default scene channel command is truncated");
        defaultChannel_ = quint8(args[0]);
        return true;
    }
    if (opcode == 0x5f || opcode == 0x75) {
        if (mode_ != 0)
            return false; // These live addresses belong to the mode-zero overlay.
        if (opcode == 0x5f)
            divider_.start(args);
        else {
            if (!args.isEmpty())
                throw Error("Divider release has no operands");
            divider_.release();
        }
        return true;
    }
    if (opcode == 0x1e) {
        QSet<int> occupied;
        for (int slot = 0; slot < 28; ++slot)
            if (actors_[slot])
                occupied.insert(slot);
        materials_.startTint(args, occupied);
        return true;
    }
    if (opcode == 0x1f) {
        if (args.size() != 3)
            throw Error("Actor tint query is truncated");
        value = materials_.active(qint32(args[2]));
        return true;
    }
    if (opcode == 0x28) {
        materials_.startMaterial(args);
        return true;
    }
    if (opcode == 0x29) {
        if (args.size() != 1)
            throw Error("Actor material release is truncated");
        materials_.releaseMaterial(qint32(args[0]));
        return true;
    }
    if (opcode == 0xa7) {
        if (args.size() != 1)
            throw Error("Actor tint cleanup is truncated");
        if (args[0] == 0xffffffffU)
            throw Error("Native all-actor tint cleanup crosses into adjacent scene tables; use "
                        "individual slots");
        const int first = qint16(args[0]), end = qint16(args[0] + 1U);
        if (first >= end)
            return true;
        checkSlot(first);
        materials_.releaseTint(first);
        if (actors_[first])
            actors_[first]->setTint(255, 255, 255);
        return true;
    }
    if (opcode == 0x3f) {
        if (args.size() != 1)
            throw Error("Actor entrance command is truncated");
        startEntrance();
        return true;
    }
    if (opcode == 0xa4) {
        if (args.size() != 1)
            throw Error("Actor return command is truncated");
        startReturn(qint32(args[0]));
        return true;
    }
    if (opcode == 0x40 || opcode == 0xa5) {
        if (args.size() != 2)
            throw Error("Actor presentation query is truncated");
        value = !presentationRecord_.isEmpty();
        return true;
    }
    if (opcode == 0x15) {
        if (args.size() != 5)
            throw Error("Actor turn command is truncated");
        const int slot = qint32(args[0]);
        checkSlot(slot);
        turns_[slot].start(rom_, qint32(args[1]), qint32(args[2]), qint32(args[3]),
                           qint32(args[4]));
        return true;
    }
    if (opcode == 0x16) {
        if (args.size() != 3)
            throw Error("Actor turn query is truncated");
        const int slot = qint32(args[2]);
        checkSlot(slot);
        value = turns_[slot].present() ? 1 : 0;
        return true;
    }
    if (opcode == 0x7b) {
        if (args.size() != 4)
            throw Error("Actor height command is truncated");
        const int slot = qint32(args[0]);
        checkSlot(slot);
        heights_[slot].start(rom_, qint32(args[1]), qint32(args[2]), qint32(args[3]),
                             actors_[slot]
                                 ? std::optional<float>(actors_[slot]->pose().actor().position.y)
                                 : std::nullopt);
        return true;
    }
    if (opcode == 0x1d || opcode == 0x48) {
        if (args.size() != 2)
            throw Error("Actor scale/opacity command is truncated");
        const int requested = qint32(args[0]);
        const int first = requested == -1 ? 0 : qint16(args[0]);
        const int end = requested == -1 ? 28 : qint16(args[0] + 1U);
        if (first >= end)
            return true;
        checkSlot(first);
        checkSlot(end - 1);
        float scale = 0;
        if (opcode == 0x1d) {
            const auto &bytes = rom_.bytes();
            const double divisor =
                std::bit_cast<double>(quint64(u32(bytes, 0x2a8b80)) << 32 | u32(bytes, 0x2a8b84));
            if (!std::isfinite(divisor) || divisor == 0)
                throw Error("Actor scale divisor is invalid");
            scale = float(double(float(qint32(args[1]))) / divisor);
            if (!std::isfinite(scale))
                throw Error("Actor scale exceeds the finite range");
        }
        for (int i = first; i < end; ++i)
            if (actors_[i]) {
                if (opcode == 0x1d)
                    actors_[i]->setUniformScale(scale);
                else
                    actors_[i]->setOpacity(quint8(args[1]));
            }
        return true;
    }
    if (opcode == 0x2a) {
        if (args.size() != 6)
            throw Error("Body selection command is truncated");
        if (mode_ == 2)
            selectBody({qint32(args[0]), qint32(args[1]), qint32(args[5]), qint32(args[2]),
                        qint32(args[3]), qint32(args[4]), 0, 0, presentation_});
        return true;
    }
    if (opcode == 0x2b) {
        if (args.size() != 3)
            throw Error("Body pose cycle query requires three operands");
        if (mode_ == 2) {
            // The dispatcher uses the comparison word twice, including as the actor slot.
            const auto &instance = actor(qint32(args[0]));
            if (!instance)
                throw Error("Body pose cycle query requires an occupied actor slot");
            value = instance->pose().bodyBusy(bodyData_);
        }
        return true;
    }
    if (opcode == 0x92 || opcode == 0x95) {
        if (args.size() != 2) throw Error("Actor roster binding is truncated");
        if (mode_ != 2) return true;
        const qint32 cell = qint32(args[1] - 1U);
        const int depth = cell / 3, lateral = cell % 3;
        for (int row = 0; row < 20; ++row) {
            const auto &record = bodyRow(row);
            const auto source = u32(record, 0x48);
            if (source && (opcode == 0x92
                    ? lordly_roster_same(quint8(source), quint8(args[1]))
                    : qint32(u32(record, 0x54)) == lateral && qint32(u32(record, 0x58)) == depth)) {
                bindRow(qint32(args[0]), row);
                break;
            }
        }
        return true;
    }
    if (opcode == 0xa6 && args.size() == 2) {
        bindMember(qint32(args[0]), qint32(args[1]));
        return true;
    }
    if (opcode == 3 || opcode == 0x14) {
        const bool create = opcode == 0x14;
        if (args.size() != (create ? 9 : 8))
            throw Error("Actor State/creation command is truncated");
        const int slot = qint32(args[0]);
        if (!create && slot == -1)
            return true;
        checkSlot(slot);
        LordlyActorSelection selection{
            slot,
            qint32(args[1]),
            qint32(args[2]),
            qint32(args[3]),
            qint32(args[create ? 8 : 7]),
            {coordinate(args[4]), coordinate(args[5]), coordinate(args[6])},
            quint8(create ? args[7] : 0),
            presentation_};
        if (create)
            actors_[slot] = ActorInstance::create(rom_, selection, mode_, height_, bodyData_);
        else {
            if (!actors_[slot])
                throw Error("Actor State requires an occupied slot");
            actors_[slot]->select(selection);
        }
        return true;
    }
    if (opcode == 7) {
        if (args.size() != 7)
            throw Error("Actor movement command is truncated");
        const int slot = qint32(args[0]);
        checkSlot(slot);
        if (!actors_[slot])
            return true;
        auto terrain = [](void *opaque, int16_t x, int16_t z, float *height) -> int {
            auto &self = *static_cast<SceneActors *>(opaque);
            if (!self.height_)
                return 0;
            *height = self.height_(2, float(x), float(z));
            return 1;
        };
        const int status =
            lordly_actor_move(&actors_[slot]->pose().actor().position, &motions_[slot], &constants_,
                              coordinate(args[1]), coordinate(args[2]), coordinate(args[3]),
                              coordinate(args[4]), qint32(args[5]), qint32(args[6]), mode_,
                              u8(actors_[slot]->record(), 0x145), terrain, this);
        if (status != LORDLY_MOTION_OK)
            throw Error(status == LORDLY_MOTION_TERRAIN ? "Movement requires terrain height"
                                                        : "Movement produced invalid arithmetic");
        return true;
    }
    if (opcode == 0xf || opcode == 0x11) {
        if (args.size() != 3)
            throw Error("Actor query is truncated");
        const int slot = qint32(args[2]);
        checkSlot(slot);
        if (opcode == 0x11)
            value = motions_[slot].present ? qint16(motions_[slot].remaining) : 0;
        else {
            if (!actors_[slot])
                throw Error("Pose query requires an occupied slot");
            value = actors_[slot]->pose().query();
        }
        return true;
    }
    return false;
}
QByteArray SceneActors::renderMaterials(int slot) {
    checkSlot(slot);
    if (!actors_[slot])
        throw Error("Material rendering requires an occupied actor slot");
    auto record = actors_[slot]->record();
    const auto commands = materials_.render(record);
    actors_[slot]->setTint(u8(record, 0x142), u8(record, 0x143), u8(record, 0x144));
    return commands;
}
void SceneActors::advanceDivider() {
    auto next = actors_;
    for (auto &actor : next) {
        if (!actor)
            continue;
        const auto position = actor->pose().actor().position;
        if (const auto channel = divider_.channel(position.x, position.z))
            actor->setChannel(*channel);
    }
    actors_ = std::move(next);
}
void SceneActors::advancePlanar() {
    auto next = actors_;
    auto motions = motions_;
    for (int i = 0; i < 28; ++i) {
        if (!next[i])
            continue;
        if (lordly_actor_advance_planar(&next[i]->pose().actor().position, &motions[i]) !=
            LORDLY_MOTION_OK)
            throw Error("Actor integration produced a nonfinite coordinate");
    }
    actors_ = std::move(next);
    motions_ = motions;
}
void SceneActors::advanceHeights() {
    auto next = actors_;
    auto heights = heights_;
    for (int i = 0; i < 28; ++i) {
        const auto step = heights[i].advance();
        if (!step)
            continue;
        if (!next[i])
            throw Error("Actor height job requires an occupied slot when applying its step");
        next[i]->addHeight(*step);
    }
    actors_ = std::move(next);
    heights_ = std::move(heights);
}
const ActorTurnJob &SceneActors::turnJob(int slot) const {
    checkSlot(slot);
    return turns_[slot];
}
void SceneActors::supplyTurnJob(int slot, ActorTurnJob job) {
    checkSlot(slot);
    turns_[slot] = std::move(job);
}
void SceneActors::advanceTurns() {
    auto next = actors_;
    auto turns = turns_;
    for (int slot = 0; slot < 28; ++slot) {
        const auto facing = turns[slot].advance(rom_);
        if (!facing)
            continue;
        if (!next[slot])
            throw Error("Actor turn requires an occupied slot when selecting its pose");
        next[slot]->select({slot, -1, -1, *facing, -1, {-1, -1, -1}, 0, 0});
    }
    actors_ = std::move(next);
    turns_ = std::move(turns);
}
void SceneActors::loadPathCatalog(int resourceIndex) {
    if (pathCatalogResource_ && *pathCatalogResource_ == resourceIndex)
        return;
    const auto directory = cutsceneResource(rom_, 0x019A856AU);
    if (resourceIndex < 0 || (resourceIndex + 1) * 4 > directory.size())
        throw Error("Sampled path resource index is outside directory 0x019A856A");
    const auto key = u32(directory, resourceIndex * 4);
    if (!key)
        throw Error("Sampled path resource entry is empty");
    const auto packed = cutsceneResource(rom_, key);
    if (packed.size() < 4)
        throw Error("Sampled path resource header is truncated");
    const auto decodedSize = u32(packed, 0);
    if (decodedSize < 12 || decodedSize > 0x200000 || (decodedSize & 3))
        throw Error("Sampled path decoded size is invalid");
    const auto decoded = decodeLzss(packed.mid(4), decodedSize);
    const int totalWords = decoded.size() / 4;
    const int pathCount = qint32(u32(decoded, 0));
    const int coordCount = qint32(u32(decoded, 4));
    const int dataOffset = qint32(u32(decoded, 8));
    if (pathCount < 0 || coordCount < 0 || dataOffset < 2 + pathCount * 2 ||
        dataOffset + coordCount > totalWords)
        throw Error("Sampled path table bounds are invalid");
    QVector<QPair<int, int>> entries;
    entries.reserve(pathCount);
    for (int i = 0; i < pathCount; ++i) {
        const int off = qint32(u32(decoded, 8 + i * 8));
        const int cnt = qint32(u32(decoded, 12 + i * 8));
        entries.append({off, cnt});
    }
    QVector<float> coords;
    coords.reserve(coordCount);
    for (int i = 0; i < coordCount; ++i) {
        const qint32 raw = qint32(u32(decoded, (dataOffset + i) * 4));
        // cutscene_actor_set_sampled_path.c adds the double 0.01 after integer division and conversion to float.
        coords.append(float(double(float(raw / 1000)) + 0.01));
    }
    pathCatalogEntries_ = std::move(entries);
    pathCatalogCoords_ = std::move(coords);
    pathCatalogDataOffset_ = dataOffset;
    pathCatalogResource_ = resourceIndex;
}
void SceneActors::startSampledPath(int resourceIndex, int slot, int pathIndex, int samples) {
    checkSlot(slot);
    if (samples <= 0 || samples > 4096)
        throw Error("Sampled path duration is outside 1..4096");
    loadPathCatalog(resourceIndex);
    if (pathIndex < 0 || pathIndex >= pathCatalogEntries_.size())
        throw Error("Sampled path index is outside the loaded catalog");
    const auto [wordOffset, count] = pathCatalogEntries_[pathIndex];
    const int rel = wordOffset - pathCatalogDataOffset_;
    if (count < 2 || rel < 0 || rel + count * 3 > pathCatalogCoords_.size())
        throw Error("Sampled path control points are outside the catalog");
    QVector<float> px(count), py(count), pz(count);
    for (int i = 0; i < count; ++i) {
        px[i] = pathCatalogCoords_[rel + i];
        py[i] = pathCatalogCoords_[rel + count + i];
        pz[i] = pathCatalogCoords_[rel + count * 2 + i];
    }
    SampledPath path;
    path.x.resize(samples);
    path.y.resize(samples);
    path.z.resize(samples);
    if (count == 2) {
        const float sx = (px[1] - px[0]) / float(samples);
        const float sy = (py[1] - py[0]) / float(samples);
        const float sz = (pz[1] - pz[0]) / float(samples);
        path.x[0] = px[0];
        path.y[0] = py[0];
        path.z[0] = pz[0];
        for (int s = 1; s < samples; ++s) {
            path.x[s] = path.x[s - 1] + sx;
            path.y[s] = path.y[s - 1] + sy;
            path.z[s] = path.z[s - 1] + sz;
        }
    } else {
        QVector<float> dist(count, 0.0f);
        for (int i = 1; i < count; ++i) {
            const float dx = px[i] - px[i - 1];
            const float dy = py[i] - py[i - 1];
            const float dz = pz[i] - pz[i - 1];
            dist[i] = dist[i - 1] + std::sqrt(dx * dx + dy * dy + dz * dz);
        }
        const float total = dist[count - 1];
        if (total == 0.0f) {
            path.x.fill(px[0]);
            path.y.fill(py[0]);
            path.z.fill(pz[0]);
        } else {
            for (int i = 1; i < count; ++i)
                dist[i] /= total;
            QVector<float> cx, cy, cz;
            solveCubicSpline(dist, px, cx);
            solveCubicSpline(dist, py, cy);
            solveCubicSpline(dist, pz, cz);
            for (int s = 0; s < samples; ++s) {
                const float t = float(1.0 / double(samples) * double(s));
                path.x[s] = evalCubicSpline(t, dist, px, cx);
                path.y[s] = evalCubicSpline(t, dist, py, cy);
                path.z[s] = evalCubicSpline(t, dist, pz, cz);
            }
        }
    }
    sampledPaths_[slot] = std::move(path);
}
bool SceneActors::sampledPathActive(int slot) const {
    checkSlot(slot);
    return sampledPaths_[slot].active();
}
void SceneActors::advancePaths() {
    // Exact cutscene_actor_update_paths.c (ROM 2A3E10 / RAM 802345E0).
    for (int slot = 0; slot < 28; ++slot) {
        auto &path = sampledPaths_[slot];
        if (!path.active())
            continue;
        const int k = path.index++;
        if (actors_[slot]) {
            auto &position = actors_[slot]->pose().actor().position;
            position.x = path.x[k];
            position.y = path.y[k];
            position.z = path.z[k];
        }
        if (path.index >= path.x.size())
            path = {};
    }
}
bool SceneActors::advancePoses(int instructionBudget) {
    if (instructionBudget < 1)
        throw Error("Actor pose budget must be positive");
    for (; nextPoseSlot_ < 28; ++nextPoseSlot_) {
        auto &actor = actors_[nextPoseSlot_];
        if (!actor)
            continue;
        configureLinkedPose(*actor);
        const int status = actor->pose().advance(instructionBudget);
        if (status == LORDLY_POSE_BUDGET)
            return false;
        if (status != LORDLY_POSE_OK)
            throw Error(actor->pose().error());
    }
    nextPoseSlot_ = 0;
    return true;
}
} // namespace lordly
