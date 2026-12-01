#include "engine/event_reaction.h"
#include "engine/effect_machine.h"
#include "engine/retail_event_gate.h"
#include "rebuild/accepted_rom.h"
#include <array>
namespace lordly {
namespace {
struct UnknownEventInput {};
}
std::optional<EventReaction> storyReaction(const QByteArray &bytes, int row, int group,
                                          int entry, int request, int answer,
                                          const QJsonObject &gates, const QMap<int,bool> &sampleFlags,
                                          QSet<int> *missingFlags) {
    if (row <= 0 || group < 0 || group >= 6 || group * 2 + 2 > bytes.size() ||
        entry < 0 || request < entry || ((entry | request) & 1) || request + 2 > bytes.size() ||
        u8(bytes, request) != 0x10)
        return {};
    const int table = u16(bytes, group * 2);
    int slot = 0;
    while (table + 2 * slot + 2 <= bytes.size() && u16(bytes, table + 2 * slot) != entry) {
        if (u16(bytes, table + 2 * slot) == 0xffff || ++slot > 255)
            return {};
    }
    if (table + 2 * slot + 2 > bytes.size())
        return {};
    constexpr quint32 program = 0x80600000, context = 0x80197b00;
    EffectMachine m;
    m.mount(0x80170954, acceptedRomBytes(0x46854, 4672), true);
    m.mount(0x80190738, acceptedRomBytes(0x66638, 1308));
    m.mount(0x80171b94, acceptedRomBytes(0x47a94, 836), true);
    m.mount(0x80172124, acceptedRomBytes(0x48024, 280), true);
    m.mount(program, bytes);
    m.registers[29] = 0x807ff000;
    const bool sharedPhase = (row == 65);
    m.byte(context, group);
    m.byte(context + 1, slot);
    m.byte(context + 2, 1);
    m.byte(context + 3, sharedPhase ? 0 : 1);
    m.half(context + 4, (request - entry) / 2);
    m.half(context + 6, row);
    m.word(context + 12, 1u << group);
    m.word(context + 16, 1u << group);
    m.word(context + (sharedPhase ? 28 : 24), program);
    m.byte(0x801936a8, row);
    m.service(0x80093380, [&] {
        if (m.registers[4] != 0x80196f60 || m.registers[5] != 512) throw UnknownEventInput{};
        m.mount(m.registers[4], QByteArray(512, 0));
    });
    EventReaction result;
    // A new invocation has a fresh register frame. Unset inputs stay unresolved.
    constexpr quint32 dialogue = 0x80005000, flagRead = 0x80005004, flagWrite = 0x80005008;
    m.word(0x8018f1b0 + (0x90 >> 3) * 4, dialogue);
    m.word(0x8018f1b0 + (0x60 >> 3) * 4, flagRead);
    m.word(0x8018f220 + (0x60 >> 3) * 4, flagWrite);
    constexpr quint32 writeTranslation = 0x801705bc;
    m.mount(writeTranslation, acceptedRomBytes(0x464bc, 20), true);
    m.word(0x8018f220 + (0xd0 >> 3) * 4, writeTranslation);
    m.observe(writeTranslation, [&] {
        const int index = qint32(m.registers[4]);
        if (index < 0 || index >= 256) throw UnknownEventInput{};
        result.translations.insert(index, quint16(m.registers[6]));
    });
    m.service(dialogue, [&] {
        if (m.registers[4] != 3) throw UnknownEventInput{};
        result.readAnswer = true;
        m.registers[2] = answer;
    });
    m.service(flagRead, [&] {
        const int key = qint16(m.registers[4]);
        const int id = std::abs(key);
        if (!result.flags.contains(id) && !sampleFlags.contains(id)) {
            if (missingFlags) missingFlags->insert(id);
            throw UnknownEventInput{};
        }
        const bool set = result.flags.value(id,sampleFlags.value(id));
        m.registers[2] = key < 0 ? !set : set;
    });
    m.service(flagWrite, [&] {
        const int flag = qint16(m.registers[4]);
        if (flag < 0 || flag >= 768) throw UnknownEventInput{};
        result.flags.insert(flag, m.registers[6] == 1);
    });
    // An empty local history permits the record write. Calendar values are
    // opaque: only the dated-history operation may consume them.
    m.mount(0x80197810, QByteArray(121 * 6, -1));
    enum Value { Unset, Known, Date };
    std::array<Value, 8> regs{};
    std::array<Value, 8> savedKinds{};
    std::array<quint16, 8> savedWords{};
    bool saved = false;
    auto require = [&](int reg) { if (regs[reg] != Known) throw UnknownEventInput{}; };
    m.observe(0x80170954, [&] {
        if (m.registers[4] != program + entry) throw UnknownEventInput{};
    });
    m.observe(0x801709b0, [&] {
        const quint32 address = m.registers[2];
        if (address < program + 12 || address + 2 > program + bytes.size() ||
            result.instructions.size() >= 256) throw UnknownEventInput{};
        const int pc = int(address - program);
        const int op = u8(bytes, pc), arg = u8(bytes, pc + 1), r = op & 7;
        const auto gate = gates.constFind(QString::number(pc));
        if (gate != gates.end()) {
            const auto edit = gate.value().toObject();
            if (!(edit["mode"] == "if" && op == 8) &&
                !(edit["mode"] == "keep" && ((edit["outcome"] == "yes" && op == 1) ||
                  (edit["outcome"] == "no" && op == 0 && arg == 0))))
                throw UnknownEventInput{};
        }
        result.instructions.append(pc);
        if (op == 8) {
            const auto dest = RetailEventGate::destination(bytes,pc);
            if (!dest) throw UnknownEventInput{};
            const int mode = RetailEventGate::transferMode(bytes,pc);
            const auto words = m.registers[29] + 80;
            if (mode == 1) {
                if (saved) throw UnknownEventInput{};
                savedKinds = regs;
                for (int i=0;i<8;++i) savedWords[i] = m.half(words+2*i);
                saved = true;
            } else if (mode == 2) {
                if (!saved) throw UnknownEventInput{};
                regs = savedKinds;
                for (int i=0;i<8;++i) m.half(words+2*i,savedWords[i]);
                saved = false;
            }
            // Opcode eight reaches the resident VM's ordinary increment.
            m.half(context+4,quint16((*dest-entry)/2-1));
        } else if (op >= 0x68 && op <= 0x6f) {
            regs[r] = Known;
        } else if (op >= 0x88 && op <= 0x8f) {
            require(r);
        } else if (op >= 0x60 && op <= 0x67) {
            if (arg >= 0xf4 && arg <= 0xf6) {
                regs[r] = Date;
            } else if ((arg & 0xf8) == 0x90 || (arg & 0xf8) == 0x60 || arg < 8) {
                require(arg & 7);
                regs[r] = Known;
            } else throw UnknownEventInput{};
        } else if (op >= 0x70 && op <= 0x77 && ((arg & 0xf8) == 0x60 || (arg & 0xf8) == 0xd0)) {
            require(r);
            require(arg & 7);
        } else if (op == 0x15) {
            if (regs[0] != Date || regs[1] != Date || regs[2] != Date) throw UnknownEventInput{};
        } else if (op == 0x10 || op == 2) {
            require(0);
        } else if (op >= 0xa0 && ((op & 3) != 0 || (op & 0xc) == 0xc)) {
            require(op & 3);
            if ((op & 0xc) != 0xc) require((op & 0xc) >> 2);
        } else if (op != 0 && op != 1) {
            throw UnknownEventInput{};
        }
    });
    try {
        // The guest has written the raw selector and request at this boundary.
        // The subsequent death-scene classification affects transition flags.
        if (!m.callUntil(0x80172124, 0x80170ac0, 60000)) return {};
    } catch (const UnknownEventInput &) {
        return {};
    }
    result.requestOffset = result.instructions.last();
    result.selector = m.half(0x8018f1a0) & 0x3fff;
    return result;
}
}
