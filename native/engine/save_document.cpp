#include "engine/save_document_internal.h"
#include "engine/capacity_placement.h"
#include "engine/class_data.h"
#include "engine/game_calendar.h"
#include "engine/item_data.h"
#include "engine/movement_runtime.h"
#include "engine/movement_types.h"
#include "engine/project.h"
#include "engine/shiftable_manifest.h"
#include "game/army/character.h"
#include "game/classes/save_compression.h"
#include "game/classes/save_format.h"
extern "C" {
#include "game/classes/save_checksums.h"
#include "game/movement/save-cache.h"
}
#include <QtEndian>
#include <QtZlib/zlib.h>
#include <algorithm>
#include <cstring>
#include <utility>

namespace lordly {
namespace {
quint32 pakChecksum(const QByteArray &buf, int offset, int length) {
    const auto *p = reinterpret_cast<const unsigned char *>(buf.constData() + offset);
    return (lc_save_byte_sum(p + 12, unsigned(length - 12), 0U) << 16) |
           lc_save_bit_sum(p + 12, unsigned(length - 12), 0U);
}
int detectPakFormat(const QByteArray &buf, int offset) {
    if (offset < 0 || offset + 12 > buf.size())
        return -1;
    const auto sig = buf.mid(offset + 4, 8);
    if (sig == "QuestOG3")
        return 0;
    if (sig == "LC05OG3!")
        return 1;
    if (sig == "LC07OG3!")
        return 4;
    if (sig == "LC10OG3!")
        return 7;
    if (sig == "LC13OG3!")
        return 10;
    return -1;
}
int pakRecordSize(int fmt) {
    return fmt == 10 ? int(LC_SAVE_EQUIP_NORMAL_BYTES)
           : fmt == 7 ? int(LC_SAVE_BAG_NORMAL_BYTES)
           : fmt == 4 ? int(LC_SAVE_CUSTOM_NORMAL_BYTES)
           : fmt == 1 ? int(LC_SAVE_EXPANDED_NORMAL_BYTES)
                      : int(LC_SAVE_NORMAL_BYTES);
}
bool validPakNote(const QByteArray &buf, int offset, int fmt) {
    const int size = pakRecordSize(fmt);
    if (offset < 0 || offset + size > buf.size())
        return false;
    if (detectPakFormat(buf, offset) != fmt)
        return false;
    return u32(buf, offset) == pakChecksum(buf, offset, size);
}
void sealPakNote(QByteArray &buf, int offset, int fmt) {
    const int size = pakRecordSize(fmt);
    put32(buf, offset, pakChecksum(buf, offset, size));
    buf.replace(offset + 4, 8,
                fmt == 10 ? QByteArray("LC13OG3!", 8)
                : fmt == 7 ? QByteArray("LC10OG3!", 8)
                : fmt == 4 ? QByteArray("LC07OG3!", 8)
                : fmt == 1 ? QByteArray("LC05OG3!", 8)
                           : QByteArray("QuestOG3", 8));
}
struct ParsedPakNote {
    bool ok = false;
    int format = 0;
    int payloadOffset = 0;
    bool compressed = false;
    QByteArray header;
    QByteArray logical;
};
ParsedPakNote parsePakNoteBytes(const QByteArray &noteBytes) {
    ParsedPakNote parsed;
    for (int payloadOff : {0, 32}) {
        if (payloadOff + 12 > noteBytes.size())
            continue;
        if (noteBytes.mid(payloadOff, 8) == "LC06ZSV1") {
            QByteArray decoded(int(LC_SAVE_EQUIP_NORMAL_BYTES), 0);
            const auto produced = lc_save_frame_decode(
                reinterpret_cast<unsigned char *>(decoded.data()), unsigned(decoded.size()),
                reinterpret_cast<const unsigned char *>(noteBytes.constData() + payloadOff),
                unsigned(noteBytes.size() - payloadOff));
            if (produced == LC_SAVE_EQUIP_NORMAL_BYTES && validPakNote(decoded, 0, 10)) {
                parsed.ok = true;
                parsed.format = 10;
                parsed.payloadOffset = payloadOff;
                parsed.compressed = true;
                parsed.header = payloadOff ? noteBytes.left(payloadOff) : QByteArray();
                parsed.logical = decoded;
                return parsed;
            }
            if (produced == LC_SAVE_BAG_NORMAL_BYTES && validPakNote(decoded, 0, 7)) {
                parsed.ok = true;
                parsed.format = 7;
                parsed.payloadOffset = payloadOff;
                parsed.compressed = true;
                parsed.header = payloadOff ? noteBytes.left(payloadOff) : QByteArray();
                parsed.logical = decoded.left(int(LC_SAVE_BAG_NORMAL_BYTES));
                return parsed;
            }
        }
        const int fmt = detectPakFormat(noteBytes, payloadOff);
        if (fmt >= 0 && validPakNote(noteBytes, payloadOff, fmt)) {
            parsed.ok = true;
            parsed.format = fmt;
            parsed.payloadOffset = payloadOff;
            parsed.compressed = false;
            parsed.header = payloadOff ? noteBytes.left(payloadOff) : QByteArray();
            parsed.logical = payloadOff ? noteBytes.mid(payloadOff) : noteBytes;
            return parsed;
        }
    }
    return parsed;
}
float beFloat(const QByteArray &buf, int offset) {
    const quint32 bits = u32(buf, offset);
    float value = 0.0f;
    std::memcpy(&value, &bits, sizeof(float));
    return value;
}
} // namespace
void SaveDocument::readCodec(const Rom &rom) {
    rom.requireSupported();
    const bool rev1 = rom.revision() == 1;
    if (rom.revision() > 1)
        throw Error("Save editing supports US revision 0 and revision 1 ROMs");
    romRevision_ = rom.revision();
    QByteArray canonicalCodecBytes;
    const QByteArray *codecRom = &rom.bytes();
    if (!rev1) {
        if (const auto manifest = ShiftableManifest::read(rom);
            manifest && manifest->shiftedScopes.contains("slab:cold-boot-loader-00040e80")) {
            canonicalCodecBytes = rom.bytes();
            ShiftableManifest::restoreShiftedWrites(canonicalCodecBytes, *manifest);
            codecRom = &canonicalCodecBytes;
        }
    }
    // Boot-loader DMA proves 40E80 -> 8016AF80; this is resident data, not the
    // early-boot address delta. Descriptor and command arrays remain ROM inputs.
    constexpr quint32 delta = 0x8012a100;
    const int tableStart = rev1 ? 0x5d364 : 0x5d344;
    const quint32 cmdRamEnd = rev1 ? 0x80190f30U : 0x80190f10U;
    const int cmdRomEnd = rev1 ? 0x66e30 : 0x66e10;
    int bit = 0, groups = 0;
    for (int at = tableStart; u32(*codecRom, at); at += 16) {
        if (++groups > 32)
            throw Error("Save descriptor group limit exceeded");
        const auto rawPointer = u32(*codecRom, at), step = u32(*codecRom, at + 4),
                   commands = u32(*codecRom, at + 8), count = u32(*codecRom, at + 12);
        if (rawPointer < 0x80000000 || rawPointer >= 0x80400000 || !count || count > 1024 || !step ||
            step > 4096 || quint64(rawPointer) + quint64(step) * count > 0x80400000 ||
            commands < 0x8016af80 || commands >= cmdRamEnd)
            throw Error("Save descriptor points outside its qualified resident range");
        // US Rev 1 shifts resident BSS >= 0x80190F10 upward by +0x20 relative to Rev 0;
        // normalize decoded RAM offsets to the Rev 0 canonical layout (Opts42 at 0x800E9C08 is unchanged).
        const quint32 pointer = (rev1 && rawPointer >= 0x80190f10U) ? (rawPointer - 0x20U) : rawPointer;
        QVector<Cell> fields;
        for (int cmd = int(commands - delta);; cmd += 3) {
            const int width = u8(*codecRom, cmd + 1) & 127;
            if (!width)
                break;
            const int bits = u8(*codecRom, cmd + 2), off = u8(*codecRom, cmd);
            if (fields.size() >= 256 || width > 4 || bits < 1 || bits > width * 8 ||
                off + width > int(step) || cmd + 3 > cmdRomEnd)
                throw Error("Invalid save descriptor field");
            fields.append({off, width, bits, 0, bool(u8(rom.bytes(), cmd + 1) & 128)});
        }
        for (quint32 n = 0; n < count; ++n)
            for (auto field : fields) {
                field.address += int(pointer & 0x1fffffff) + int(n * step);
                field.bit = bit;
                bit += field.bits;
                codec_.append(field);
            }
    }
    if (groups != 21 || bit != 49433)
        throw Error("Unrecognized packed-save layout");
    // The same boot-loaded resident region holds the increment routine's table
    // at live 80187000. Month indexes are 1..15, not the old browser's 1..12.
    // Resident movement-type aggregation ROM40F88 reads seven priority bytes.
    if (rev1) {
        movementOrder_ = rom.bytes().mid(0x5cedc, 7);
        derivedMovement_ = false;
        monthLengths_ = rom.bytes().mid(0x5cf20, 15);
    } else {
        movementOrder_ = MovementTypes::load(rom).priorityBytes();
        derivedMovement_ = MovementTypes::hasInstalledRuntime(rom);
        if (derivedMovement_) {
            const auto classes = ClassData::load(rom);
            for (const auto &entry : classes.entries())
                movementRecords_ += entry.record;
        }
        monthLengths_ = rom.bytes().mid(0x5cf00, 15);
    }
    for (auto day : monthLengths_)
        if (quint8(day) < 1 || quint8(day) > 30)
            throw Error("Unrecognized calendar month length");
}
void SaveDocument::setMovementRules(const Project &project) {
    if (project.rom().revision() == 1) {
        movementOrder_ = project.rom().bytes().mid(0x5cedc, 7);
        derivedMovement_ = false;
        movementRecords_.clear();
        return;
    }
    movementOrder_ = project.movementTypes().priorityBytes();
    derivedMovement_ = project.movementTypes().requiresRuntime();
    movementRecords_.clear();
    if (derivedMovement_) {
        const auto classes = project.classData();
        for (const auto &entry : classes.entries())
            movementRecords_ += entry.record;
    }
    if (!ram_.isEmpty())
        restoreMovementCache(ram_);
}
bool SaveDocument::movementCacheAddress(int at) const {
    return derivedMovement_ &&
           ((at >= sourceBase_ + 24 && at < sourceBase_ + 30 * 25 && (at - sourceBase_) % 25 == 24) ||
            (at >= 0x1969b8 + 9 && at < 0x1969b8 + 10 * 11 && (at - 0x1969b8) % 11 == 9));
}
void SaveDocument::restoreMovementCache(QByteArray &ram) const {
    if (!derivedMovement_ || movementRecords_.isEmpty() || ram.size() < 0x200000)
        return;
    lc_refresh_movement_cache(
        reinterpret_cast<unsigned char *>(ram.data() + sourceBase_),
        reinterpret_cast<unsigned char *>(ram.data() + 0x1969b8),
        reinterpret_cast<const unsigned char *>(ram.constData() + 0x193bc0),
        reinterpret_cast<const unsigned char *>(movementRecords_.constData()),
        unsigned(movementRecords_.size() / 72),
        reinterpret_cast<const unsigned char *>(movementOrder_.constData()),
        unsigned(movementOrder_.size()));
}
int SaveDocument::daysInMonth(unsigned year, unsigned month) const {
    return gameMonthLength(monthLengths_, year, month);
}
SaveDocument SaveDocument::newArmy(const Project &project) {
    SaveDocument result;
    const auto capacity = CapacityPlacement::read(project.rom());
    result.readCodec(capacity ? capacity->canonical(project.rom()) : project.rom());
    result.setMovementRules(project);
    result.data_ = QByteArray(LC_SAVE_IMAGE_BYTES, 0);
    result.format_ = Format::Battery;
    result.slot_ = 0;
    result.classCount_ = int(project.records(Table::Classes).size());
    auto classes = project.classData();
    auto items = project.itemData();
    QByteArray record(56, 0), classBytes, itemBytes;
    record[17] = char(0x51);
    record[18] = char(0x51);
    record[52] = 1;
    for (const auto &entry : classes.entries())
        classBytes += entry.record;
    for (const auto &entry : items.entries())
        itemBytes += entry.record;
    quint32 seed = 1;
    const auto random = [](void *state) -> uint32_t {
        auto &n = *static_cast<quint32 *>(state);
        n = n * 1664525U + 1013904223U;
        return n >> 1;
    };
    if (!lordly_character_initialize(
            reinterpret_cast<uint8_t *>(record.data()), 1,
            reinterpret_cast<const uint8_t *>(classBytes.constData()),
            unsigned(classes.entries().size()),
            reinterpret_cast<const uint8_t *>(itemBytes.constData()),
            unsigned(items.entries().size()), random, &seed))
        throw Error("Cannot initialize the starting character");
    for (int i = 0; i < 13; ++i)
        record[i] = char(i < 6 ? QByteArray("Magnus")[i] + 16 : 255);
    QByteArray memory(0x400000, 0);
    // Initialize OB64's 18-byte Opts42 block (D_800E9C08 = D_800ABD80: repeat timing,
    // text speed 0x0200, battle animations ON, sound defaults) so new saves do not stall
    // cutscene text playback on zero text speed.
    static constexpr char defaultOpts[18] = {
        0x05, 0x00, 0x02, 0x00, 0x02, 0x00, 0x01, 0x01, 0x01,
        0x01, 0x01, 0x01, 0x01, 0x01, 0x02, 0x01, 0x01, 0x00};
    memory.replace(0x0e9c08, 18, defaultOpts, 18);
    memory[save_detail::roster + 17] = 1;
    memory[save_detail::roster + 18] = 1;
    memory.replace(0x193ab0, 6, QByteArray(6, 7));
    memory.replace(0x1977d8, 30, QByteArray(30, 31));
    memory.replace(save_detail::roster + save_detail::stride, 56, record);
    put8(memory, 0x197711, 1);
    put16(memory, 0x196a30, 251);
    put8(memory, 0x196a32, 3);
    put8(memory, 0x196a33, 3);
    // Only persistent fields are encoded. Empty slots, spare bits and the second
    // save slot start empty; no story or tester-save state is inherited.
    for (const auto &cell : result.codec_) {
        const auto value = save_detail::number(memory, cell.address, cell.bytes);
        for (int b = 0; b < cell.bits; ++b) {
            const int bit = cell.bit + b, at = 16 + 0x2a + bit / 8, shift = 7 - bit % 8;
            put8(result.data_, at,
                 quint8(u8(result.data_, at) | (((value >> (cell.bits - 1 - b)) & 1) << shift)));
        }
    }
    // Match OB64's boot_resource_probe_id_materialize / dispatch_prepare layout so
    // retail and modded ROMs recognize Slot 0 as occupied (nonzero generation word
    // at record + 0x0C) and Slots 1, 14, and 15 as valid clean empty/options slots
    // instead of reporting SRAM corruption or crashing the Load Game menu.
    put32(result.data_, 16 + 0x0C, 1U);
    result.syncPreviewHeader(result.data_, 16, memory, QByteArray(0x400000, 0), true);
    lc_save_record_seal(reinterpret_cast<unsigned char *>(result.data_.data()),
                        16, 14, 0);
    lc_save_record_seal(reinterpret_cast<unsigned char *>(result.data_.data() + 16),
                        LC_SAVE_NORMAL_BYTES, 0, 0);
    lc_save_record_seal(
        reinterpret_cast<unsigned char *>(result.data_.data() + 16 + LC_SAVE_NORMAL_BYTES),
        LC_SAVE_NORMAL_BYTES, 1, 0);
    result.data_.replace(int(lc_save_record_offset(15, 0)) + 4, 8, "QuestOG3");
    const int targetBagCap =
        project.tools()
            ? std::clamp(project.tools()->gameRules().value("consumableBagCapacity"), 40, 254)
            : 40;
    const bool needsBagFormat =
        project.records(Table::Consumables).size() > 45 || targetBagCap > 40;
    const int targetEquipCap =
        project.records(Table::Items).size() > 278
            ? std::clamp(int(project.records(Table::Items).size()), 279, 510)
            : 278;
    const bool needsEquipFormat = targetEquipCap > 278;
    if (needsEquipFormat) {
        QByteArray scratch(LC_SAVE_UPGRADE_WORK_BYTES, 0);
        if (!lc_save_upgrade_equip_image(
                reinterpret_cast<unsigned char *>(result.data_.data()),
                unsigned(result.data_.size()),
                reinterpret_cast<unsigned char *>(scratch.data()), unsigned(scratch.size())))
            throw Error("Cannot initialize expanded equipment-inventory save layout");
        const int rec0 = int(lc_save_record_offset(0, 10));
        if (needsBagFormat) {
            const int bagOff = rec0 + int(LC_SAVE_BAG_OFFSET);
            put8(result.data_, bagOff + 123, 1);
            put8(result.data_, bagOff + 124, quint8(targetBagCap));
        }
        const int eqOff = rec0 + int(LC_SAVE_EQUIP_OFFSET);
        put8(result.data_, eqOff, 1);
        put16(result.data_, eqOff + 2, quint16(targetEquipCap));
        lc_save_record_seal(
            reinterpret_cast<unsigned char *>(result.data_.data() + rec0),
            LC_SAVE_EQUIP_NORMAL_BYTES, 0, 10);
    } else if (needsBagFormat) {
        QByteArray scratch(LC_SAVE_UPGRADE_WORK_BYTES, 0);
        if (!lc_save_upgrade_bag_image(
                reinterpret_cast<unsigned char *>(result.data_.data()),
                unsigned(result.data_.size()),
                reinterpret_cast<unsigned char *>(scratch.data()), unsigned(scratch.size())))
            throw Error("Cannot initialize expanded consumable-bag save layout");
        const int bagOff = int(lc_save_record_offset(0, 7)) + int(LC_SAVE_BAG_OFFSET);
        put8(result.data_, bagOff + 123, 1);
        put8(result.data_, bagOff + 124, quint8(targetBagCap));
        lc_save_record_seal(
            reinterpret_cast<unsigned char *>(result.data_.data() + lc_save_record_offset(0, 7)),
            LC_SAVE_BAG_NORMAL_BYTES, 0, 7);
    }
    result = open(project.rom(), result.data_, result.classCount_);
    result.setMovementRules(project);
    result.apply(result.planCreateUnit(1, 5, classes), true);
    return result;
}
void SaveDocument::syncPreviewHeader(QByteArray &buffer, int recordOffset, const QByteArray &ram,
                                     const QByteArray &previousRam, bool forceAll) const {
    if (recordOffset < 0 || recordOffset + 0x2a > buffer.size() || ram.size() < 0x197200)
        return;
    const bool hasPrev = !forceAll && previousRam.size() >= 0x197200;
    if (!hasPrev || u8(ram, 0x193686) != u8(previousRam, 0x193686)) {
        quint8 chapter = 0;
        const quint8 flags0 = u8(ram, 0x193686);
        for (int bit = 1; bit <= 4; ++bit) {
            if (flags0 & (1U << bit))
                ++chapter;
            else
                break;
        }
        put8(buffer, recordOffset + 0x10, chapter);
    }
    if (!hasPrev || u8(ram, 0x1936ab) != u8(previousRam, 0x1936ab))
        put8(buffer, recordOffset + 0x11, u8(ram, 0x1936ab));
    if (!hasPrev || u8(ram, 0x1936aa) != u8(previousRam, 0x1936aa))
        put8(buffer, recordOffset + 0x12, u8(ram, 0x1936aa));
    if (forceAll)
        put8(buffer, recordOffset + 0x13, 0);
    if (!hasPrev || ram.mid(0x196a28, 4) != previousRam.mid(0x196a28, 4))
        buffer.replace(recordOffset + 0x14, 4, ram.mid(0x196a28, 4));
    auto resolveHero = [&](const QByteArray &mem) -> QPair<int, QByteArray> {
        int hero = -1;
        for (int id = 1; id < 100 && hero < 0; ++id) {
            const quint8 c = u8(mem, save_detail::roster + id * save_detail::stride + 17);
            if (c >= 0x51 && c <= 0x53)
                hero = id;
        }
        for (int id = 1; id < 100 && hero < 0; ++id) {
            const quint8 c = u8(mem, save_detail::roster + id * save_detail::stride + 18);
            if (c >= 0x51 && c <= 0x53)
                hero = id;
        }
        if (hero < 0) {
            const int lead = u8(mem, sourceBase_ + 2);
            if (lead >= 1 && lead < 100 && u8(mem, save_detail::roster + lead * save_detail::stride + 17))
                hero = lead;
            else if (u8(mem, save_detail::roster + save_detail::stride + 17))
                hero = 1;
        }
        QByteArray ascii(17, char(0));
        if (hero >= 1 && hero < 100) {
            const int base = save_detail::roster + hero * save_detail::stride;
            for (int i = 0; i < 13; ++i) {
                const quint8 b = u8(mem, base + i);
                if (b == 255)
                    break;
                const int ch = int(b) - 16;
                ascii[i] = char((ch >= 32 && ch < 127) ? ch : '?');
            }
        }
        return {hero, ascii};
    };
    const auto curHero = resolveHero(ram);
    if (curHero.first >= 1 && (!hasPrev || curHero != resolveHero(previousRam)))
        buffer.replace(recordOffset + 0x18, 17, curHero.second);
}
SaveDocument SaveDocument::open(const Rom &rom, const QByteArray &bytes, int classCount) {
    if (classCount < 165 || classCount > 256)
        throw Error("Invalid save class catalog");
    SaveDocument result;
    result.original_ = bytes;
    const auto capacity = CapacityPlacement::read(rom);
    const auto classPlacement = ClassPlacement::read(rom);
    result.classCount_ =
        classPlacement
            ? std::max(classCount, std::clamp(classPlacement->layout.count, 165, 256))
            : classCount;
    if (classPlacement && classPlacement->layout.itemInventoryCapacity > 40)
        result.romBagCapacity_ = std::clamp(classPlacement->layout.itemInventoryCapacity, 40, 254);
    if (classPlacement && classPlacement->layout.equipmentInventoryCapacity > 278)
        result.romEquipCapacity_ =
            std::clamp(classPlacement->layout.equipmentInventoryCapacity, 279, 510);
    result.readCodec(capacity ? capacity->canonical(rom) : rom);
    // Capacity canonicalization also unwraps movement hooks. Recover the authored
    // rules from the complete input before decoding its three-bit saved caches.
    if (capacity && MovementTypes::hasInstalledRuntime(rom)) {
        result.movementOrder_ = MovementTypes::load(rom).priorityBytes();
        result.derivedMovement_ = true;
        result.movementRecords_.clear();
        const auto classes = ClassData::load(rom);
        for (const auto &entry : classes.entries())
            result.movementRecords_ += entry.record;
    }
    const auto hasBatteryMagic = [](const QByteArray &b) {
        if (b.size() < 0x8000)
            return false;
        if (b.mid(LC_SAVE_PACK_SUSPEND_OFFSET, 8) == "LC06ZSV1" ||
            b.mid(LC_SAVE_PACK_CUSTOM_SUSPEND_OFFSET, 8) == "LC06ZSV1" ||
            b.mid(LC_SAVE_PACK_BAG_SUSPEND_OFFSET, 8) == "LC06ZSV1" ||
            b.mid(LC_SAVE_PACK_EQUIP_SUSPEND_OFFSET, 8) == "LC06ZSV1" ||
            b.mid(LC_SAVE_PACK_IMAGE_MARKER, 8) == "LC06SRA2" ||
            b.mid(LC_SAVE_PACK_IMAGE_MARKER, 8) == "LC08SRA4" ||
            b.mid(LC_SAVE_PACK_IMAGE_MARKER, 8) == "LC10SRA5" ||
            b.mid(LC_SAVE_PACK_IMAGE_MARKER, 8) == "LC13SRA6" ||
            b.mid(LC_SAVE_CUSTOM_IMAGE_MARKER, 8) == "LC07SRA3")
            return true;
        for (int at : {0x14, 0x1864, 0x1884, 0x18c4, 0x1af4, 0x1cd4, 0x30b4, 0x30f4, 0x3174, 0x35d4, 0x3994})
            if (b.mid(at, 8) == "QuestOG3" || b.mid(at, 8) == "LC05OG3!" ||
                b.mid(at, 8) == "LC07OG3!" || b.mid(at, 8) == "LC10OG3!" ||
                b.mid(at, 8) == "LC13OG3!")
                return true;
        return false;
    };
    auto tryOpenMpk = [&](const QByteArray &raw) -> bool {
        if (raw.size() != 0x8000)
            return false;
        QVector<PakNote> found;
        QByteArray assembled;
        for (int noteIdx = 0; noteIdx < 16; ++noteIdx) {
            const int entry = 0x300 + noteIdx * 32;
            const quint8 status = u8(raw, entry + 8);
            const quint16 startPage = u16(raw, entry + 6);
            if (!(status & 0x02) || startPage < 5 || startPage >= 128)
                continue;
            QVector<int> pages;
            QVector<bool> visited(128, false);
            int page = int(startPage);
            bool validChain = true;
            while (page >= 5 && page < 128) {
                if (visited[page] || pages.size() >= 123) {
                    validChain = false;
                    break;
                }
                visited[page] = true;
                pages.append(page);
                const quint16 next = u16(raw, 0x100 + page * 2);
                if (next == 0x0001)
                    break;
                if (next < 5 || next >= 128) {
                    validChain = false;
                    break;
                }
                page = int(next);
            }
            if (!validChain || pages.isEmpty())
                continue;
            QByteArray noteBytes;
            noteBytes.reserve(pages.size() * 256);
            for (int p : pages)
                noteBytes += raw.mid(p * 256, 256);
            const auto parsed = parsePakNoteBytes(noteBytes);
            if (!parsed.ok)
                continue;
            PakNote note;
            note.noteIndex = noteIdx;
            note.format = parsed.format;
            note.offset = int(assembled.size());
            note.size = pakRecordSize(parsed.format);
            note.payloadOffset = parsed.payloadOffset;
            note.rawCapacity = int(noteBytes.size());
            note.compressed = parsed.compressed;
            note.header = parsed.header;
            note.pages = pages;
            assembled += parsed.logical;
            found.append(note);
        }
        if (found.isEmpty())
            return false;
        result.format_ = Format::Pak;
        result.blob_ = raw;
        result.data_ = assembled;
        result.pakNotes_ = found;
        result.expanded_ = std::any_of(found.begin(), found.end(), [](const PakNote &n) { return n.format >= 1; });
        result.batteryFormat_ =
            std::any_of(found.begin(), found.end(), [](const PakNote &n) { return n.format >= 10; })
                ? 10
                : std::any_of(found.begin(), found.end(), [](const PakNote &n) { return n.format >= 7; })
                      ? 7
                      : std::any_of(found.begin(), found.end(), [](const PakNote &n) { return n.format >= 4; })
                            ? 4
                            : int(result.expanded_);
        for (const auto &slot : result.saveSlots())
            if (slot.valid) {
                result.selectSlot(slot.id);
                break;
            }
        if (result.slot_ < 0)
            throw Error("No populated Controller Pak note passed validation");
        return true;
    };
    auto tryOpenRawPak = [&](const QByteArray &raw) -> bool {
        if (raw.size() != 0x1900 && raw.size() != int(LC_SAVE_NORMAL_BYTES) &&
            raw.size() != int(LC_SAVE_EXPANDED_NORMAL_BYTES) &&
            raw.size() != int(LC_SAVE_CUSTOM_NORMAL_BYTES) &&
            raw.size() != int(LC_SAVE_BAG_NORMAL_BYTES) &&
            raw.size() != int(LC_SAVE_EQUIP_NORMAL_BYTES))
            return false;
        const auto parsed = parsePakNoteBytes(raw);
        if (!parsed.ok)
            return false;
        result.format_ = Format::Pak;
        result.data_ = parsed.logical;
        result.pakNotes_ = {{0, parsed.format, 0, pakRecordSize(parsed.format),
                             parsed.payloadOffset, int(raw.size()), parsed.compressed,
                             parsed.header, {}}};
        result.expanded_ = parsed.format >= 1;
        result.batteryFormat_ = parsed.format >= 10 ? 10 : parsed.format >= 7 ? 7 : parsed.format >= 4 ? 4 : int(result.expanded_);
        if (!result.validSlot(0))
            throw Error("Controller Pak note failed roster validation");
        result.selectSlot(0);
        return true;
    };
    if (bytes.size() == 0x8000 || bytes.size() == 0x10000) {
        if (hasBatteryMagic(bytes) || hasBatteryMagic(save_detail::swapWords(bytes))) {
            result.format_ = Format::Battery;
            result.data_ = bytes;
            if (!hasBatteryMagic(result.data_)) {
                result.data_ = save_detail::swapWords(bytes);
                result.swapped_ = true;
            }
            const int version =
                lc_save_image_version(reinterpret_cast<const unsigned char *>(result.data_.constData()),
                                      unsigned(result.data_.size()));
            if (version < 0)
                throw Error("Incomplete or unrecognized expanded battery-save layout");
            result.expanded_ = version != 0;
            result.batteryFormat_ = version >= 6 ? 10 : version >= 5 ? 7 : version >= 3 ? 4 : int(result.expanded_);
            result.compressed_ = version == 2 || version == 4 || version == 5 || version == 6;
            const int suspendOffset = save_detail::recordOffset(15, result.batteryFormat_);
            if (result.compressed_) {
                QByteArray logical(LC_SAVE_PACK_MAX_BYTES, 0);
                const auto size = lc_save_read_compressed(
                    reinterpret_cast<const unsigned char *>(result.data_.constData()),
                    unsigned(result.data_.size()), reinterpret_cast<unsigned char *>(logical.data()),
                    unsigned(logical.size()));
                if (size) {
                    result.compressedSuspendSize_ = int(size);
                    if (result.data_.size() < suspendOffset + int(size))
                        result.data_.resize(suspendOffset + int(size));
                    result.data_.replace(suspendOffset, int(size), logical.constData(), int(size));
                }
                // A corrupt suspend stays byte-for-byte in the source image while
                // valid normal slots remain available for recovery and editing.
            }
            for (const auto &slot : result.saveSlots())
                if (slot.valid) {
                    result.selectSlot(slot.id);
                    break;
                }
            if (result.slot_ < 0)
                throw Error("No populated battery-save slot passed validation");
        } else if (!tryOpenMpk(bytes)) {
            throw Error("No Ogre Battle 64 battery-save or Controller Pak signature");
        }
    } else if (tryOpenRawPak(bytes)) {
        // Opened raw Controller Pak note.
    } else {
        if (rom.revision() == 1)
            throw Error("US Rev 1 save editing supports Battery SRAM (.sra/.SaveRAM) and Controller Pak (.mpk) files; raw Rev 1 savestates are not supported.");
        if (capacity) {
            result.sourceBase_ = int((capacity->base + 0x3800) & 0x1fffffff);
            result.activeSourceBase_ = int((capacity->base + 0x3e00) & 0x1fffffff);
        }
        result.blob_ = bytes;
        if (bytes.startsWith(save_detail::rzipMagic)) {
            if (bytes.size() < 20)
                throw Error("Truncated RZIP header");
            result.format_ = Format::Rzip;
            const quint32 chunk = qFromLittleEndian<quint32>(bytes.constData() + 8);
            const quint64 total = qFromLittleEndian<quint64>(bytes.constData() + 12);
            if (!chunk || chunk > 16 * 1024 * 1024 || total < 0x800000 || total > 128 * 1024 * 1024)
                throw Error("Invalid RZIP size limits");
            result.chunkSize_ = int(chunk);
            result.blob_.clear();
            qsizetype at = 20;
            while (quint64(result.blob_.size()) < total) {
                if (at + 4 > bytes.size())
                    throw Error("Truncated RZIP chunk header");
                const auto size = qFromLittleEndian<quint32>(bytes.constData() + at);
                at += 4;
                if (!size || quint64(at) + size > quint64(bytes.size()))
                    throw Error("Truncated RZIP chunk");
                const auto expected =
                    quint32(std::min(quint64(chunk), total - quint64(result.blob_.size())));
                QByteArray decoded(qsizetype(expected), 0);
                uLongf produced = expected;
                uLong consumed = size;
                const int status =
                    uncompress2(reinterpret_cast<Bytef *>(decoded.data()), &produced,
                                reinterpret_cast<const Bytef *>(bytes.constData() + at), &consumed);
                if (status != Z_OK || produced != expected || consumed != size)
                    throw Error("Invalid RZIP chunk or declared output length");
                result.blob_ += decoded;
                at += size;
            }
            if (at != bytes.size())
                throw Error("Unexpected trailing RZIP bytes");
        } else if (bytes.size() == 0x400000 || bytes.size() == 0x800000)
            result.format_ = Format::Ram;
        else if (bytes.size() > 0x800000 && bytes.size() <= 128 * 1024 * 1024)
            result.format_ = Format::State;
        else
            throw Error("Unsupported save format or size");
        result.data_ = result.format_ == Format::Ram
                           ? bytes
                           : save_detail::swapWords(result.blob_.first(0x800000));
        result.ram_ = result.data_;
        if (classPlacement && classPlacement->layout.itemInventory) {
            const int base = int(classPlacement->layout.itemInventory & 0x1fffffff);
            const int cap = std::clamp(classPlacement->layout.itemInventoryCapacity, 40, 254);
            if (base >= 0 && base + cap * 4 <= result.ram_.size()) {
                result.bagBase_ = base;
                result.ramBagCapacity_ = cap;
            }
        }
        if (classPlacement && classPlacement->layout.equipmentInventory) {
            const int base = int(classPlacement->layout.equipmentInventory & 0x1fffffff);
            const int cap = std::clamp(classPlacement->layout.equipmentInventoryCapacity, 279, 510);
            if (base >= 0 && base + cap * 4 <= result.ram_.size()) {
                result.equipBase_ = base;
                result.ramEquipCapacity_ = cap;
            }
        }
        if (!save_detail::rosterPresent(result.ram_))
            throw Error("No populated roster at the supported runtime address");
    }
    result.originalData_ = result.data_;
    return result;
}
QByteArray SaveDocument::decode(int slot) const {
    QByteArray ram(0x400000, 0);
    const int recAt = slotOffset(slot);
    const int base = recAt + 0x2a;
    for (const auto &cell : codec_) {
        quint32 value = 0;
        for (int b = 0; b < cell.bits; ++b) {
            const int bit = cell.bit + b;
            value = (value << 1) | ((u8(data_, base + bit / 8) >> (7 - bit % 8)) & 1);
        }
        if (cell.sign && cell.bits < 32 && (value & (1U << (cell.bits - 1))))
            value |= ~((1U << cell.bits) - 1);
        save_detail::writeNumber(ram, cell.address, cell.bytes, value);
    }
    if (slotFormat(slot) >= 7) {
        const int bagOff = recAt + int(LC_SAVE_BAG_OFFSET);
        if (bagOff + int(LC_SAVE_BAG_BYTES) <= data_.size() && u8(data_, bagOff + 123) == 1) {
            for (int s = 0; s < 30; ++s) {
                for (int j = 0; j < 10; ++j) {
                    const quint32 hi = save_detail::bagGetBits(data_, bagOff, (s * 10 + j) * 3, 3);
                    const int at = sourceBase_ + s * 25 + 13 + j;
                    put8(ram, at, quint8((u8(ram, at) & 0x1FU) | (hi << 5)));
                }
            }
            for (int i = 0; i < 40; ++i) {
                const quint32 hi = save_detail::bagGetBits(data_, bagOff + 113, i * 2, 2);
                const int at = 0x193ac0 + i * 4;
                put16(ram, at, quint16((u16(ram, at) & 0x3FU) | (hi << 6)));
            }
            const int cap = std::clamp<int>(u8(data_, bagOff + 124), 40, 254);
            for (int i = 40; i < cap; ++i) {
                const int at = save_detail::extraBagOffset + (i - 40) * 4;
                put16(ram, at, quint16(u8(data_, bagOff + 132 + (i - 40) * 2)));
                put8(ram, at + 2, 0);
                put8(ram, at + 3, u8(data_, bagOff + 132 + (i - 40) * 2 + 1));
            }
        }
    }
    if (slotFormat(slot) >= 10) {
        const int eqOff = recAt + int(LC_SAVE_EQUIP_OFFSET);
        if (eqOff + int(LC_SAVE_EQUIP_BYTES) <= data_.size() && u8(data_, eqOff) == 1) {
            const int cap = std::clamp<int>(int(u16(data_, eqOff + 2)), 278, 510);
            for (int i = 278; i < cap; ++i) {
                const int at = save_detail::extraEquipOffset + (i - 278) * 4;
                const quint16 packed = u16(data_, eqOff + 8 + (i - 278) * 2);
                put16(ram, at, quint16(packed >> 7));
                put8(ram, at + 2, 0);
                put8(ram, at + 3, quint8(packed & 0x7FU));
            }
        }
    }
    restoreMovementCache(ram);
    return ram;
}
int SaveDocument::slotOffset(int slot) const {
    if (format_ == Format::Pak)
        return (slot >= 0 && slot < pakNotes_.size()) ? pakNotes_[slot].offset : -1;
    return save_detail::recordOffset(slot, batteryFormat_);
}
bool SaveDocument::validSlotRecord(const QByteArray &buffer, int slot) const {
    const int at = slotOffset(slot), size = slotSize(slot);
    if (at < 0 || !size || at + size > buffer.size())
        return false;
    if (format_ == Format::Pak)
        return validPakNote(buffer, at, slotFormat(slot));
    return lc_save_record_valid(reinterpret_cast<const unsigned char *>(buffer.constData() + at),
                                unsigned(size), unsigned(slot), unsigned(slotFormat(slot)));
}
bool SaveDocument::sealSlot(QByteArray &buffer, int slot) const {
    const int at = slotOffset(slot), size = slotSize(slot);
    if (at < 0 || !size || at + size > buffer.size())
        return false;
    if (format_ == Format::Pak) {
        sealPakNote(buffer, at, slotFormat(slot));
        return true;
    }
    return lc_save_record_seal(reinterpret_cast<unsigned char *>(buffer.data() + at),
                               unsigned(size), unsigned(slot), unsigned(slotFormat(slot))) != 0;
}
QVector<int> SaveDocument::allSlotIds() const {
    if (format_ == Format::Pak) {
        QVector<int> ids;
        for (int i = 0; i < pakNotes_.size(); ++i)
            ids.append(i);
        return ids;
    }
    return {0, 1, 15};
}
QVector<int> SaveDocument::normalSlotIds() const {
    if (format_ == Format::Pak)
        return allSlotIds();
    return {0, 1};
}
bool SaveDocument::validSlot(int slot) const {
    if (format_ == Format::Battery && slot == 15 && compressed_ && !compressedSuspendSize_)
        return false;
    const int at = slotOffset(slot), size = slotSize(slot);
    if (at < 0 || !size || at + size > data_.size())
        return false;
    if (!validSlotRecord(data_, slot))
        return false;
    if (u8(data_, at + 12) == 255 || (format_ == Format::Battery && slot == 15 && !u32(data_, at)))
        return false;
    return save_detail::rosterPresent(decode(slot));
}
int SaveDocument::slotFormat(int slot) const {
    if (format_ == Format::Pak)
        return (slot >= 0 && slot < pakNotes_.size()) ? pakNotes_[slot].format : 0;
    if (batteryFormat_ >= 10) {
        if (slot == 15 && compressedSuspendSize_ == LC_SAVE_EQUIP_CAPACITY_SUSPEND_BYTES)
            return 11;
        if (slot == 15 && compressedSuspendSize_ == LC_SAVE_EQUIP_LARGE_SUSPEND_BYTES)
            return 12;
        return 10;
    }
    if (batteryFormat_ >= 7) {
        if (slot == 15 && compressedSuspendSize_ == LC_SAVE_BAG_CAPACITY_SUSPEND_BYTES)
            return 8;
        if (slot == 15 && compressedSuspendSize_ == LC_SAVE_BAG_LARGE_SUSPEND_BYTES)
            return 9;
        return 7;
    }
    if (slot == 15 && compressedSuspendSize_ == LC_SAVE_CUSTOM_CAPACITY_SUSPEND_BYTES)
        return 5;
    if (slot == 15 && compressedSuspendSize_ == LC_SAVE_CUSTOM_LARGE_SUSPEND_BYTES)
        return 6;
    if (batteryFormat_ >= 4)
        return 4;
    if (slot == 15 && compressedSuspendSize_ == LC_SAVE_CAPACITY_SUSPEND_BYTES)
        return 3;
    return slot == 15 && compressedSuspendSize_ == LC_SAVE_LARGE_SUSPEND_BYTES ? 2
                                                                               : int(expanded_);
}
int SaveDocument::slotBagCapacity(int slot) const {
    if (!battery())
        return ramBagCapacity_;
    if (slot < 0 || slotFormat(slot) < 7)
        return 40;
    const int bagOff = slotOffset(slot) + int(LC_SAVE_BAG_OFFSET);
    int savedCap = 40;
    if (bagOff >= 0 && bagOff + int(LC_SAVE_BAG_BYTES) <= data_.size() && u8(data_, bagOff + 123) == 1)
        savedCap = std::clamp<int>(u8(data_, bagOff + 124), 40, 254);
    return std::clamp(std::max(savedCap, romBagCapacity_), 40, 254);
}
int SaveDocument::bagCapacity() const {
    return slotBagCapacity(slot_);
}
int SaveDocument::slotEquipCapacity(int slot) const {
    if (!battery())
        return ramEquipCapacity_;
    if (slot < 0 || slotFormat(slot) < 10)
        return 278;
    const int eqOff = slotOffset(slot) + int(LC_SAVE_EQUIP_OFFSET);
    int savedCap = 278;
    if (eqOff >= 0 && eqOff + int(LC_SAVE_EQUIP_BYTES) <= data_.size() && u8(data_, eqOff) == 1)
        savedCap = std::clamp<int>(int(u16(data_, eqOff + 2)), 278, 510);
    return std::clamp(std::max(savedCap, romEquipCapacity_), 278, 510);
}
int SaveDocument::equipCapacity() const {
    return slotEquipCapacity(slot_);
}
bool SaveDocument::isEquipExtraAddress(int at) const {
    const int cap = equipCapacity();
    return cap > 278 && at >= save_detail::extraEquipOffset &&
           at < save_detail::extraEquipOffset + (cap - 278) * 4;
}
void SaveDocument::encodeEquipBank(QByteArray &buffer, int recordOffset, const QByteArray &ram,
                                   int capacity) const {
    const int eqOff = recordOffset + int(LC_SAVE_EQUIP_OFFSET);
    if (eqOff < 0 || eqOff + int(LC_SAVE_EQUIP_BYTES) > buffer.size())
        throw Error("Equipment inventory extension bank is outside this save record");
    buffer.replace(eqOff, int(LC_SAVE_EQUIP_BYTES), QByteArray(int(LC_SAVE_EQUIP_BYTES), 0));
    const int cap = std::clamp(capacity, 278, 510);
    put8(buffer, eqOff, 1);
    put16(buffer, eqOff + 2, quint16(cap));
    for (int i = 278; i < cap; ++i) {
        const int at = save_detail::extraEquipOffset + (i - 278) * 4;
        const quint16 id = u16(ram, at);
        const quint8 tot = u8(ram, at + 3);
        if (id > 510)
            throw Error("Equipment ID exceeds the 1..510 custom equipment limit");
        const quint16 packed = quint16(((id & 0x1FFU) << 7) | (tot & 0x7FU));
        put16(buffer, eqOff + 8 + (i - 278) * 2, packed);
    }
}
bool SaveDocument::isBagAddress(int at) const {
    if (at >= 0x193ac0 && at < 0x193ac0 + 40 * 4)
        return true;
    const int cap = bagCapacity();
    if (cap > 40 && at >= save_detail::extraBagOffset &&
        at < save_detail::extraBagOffset + (cap - 40) * 4)
        return true;
    if (at >= sourceBase_ && at < sourceBase_ + 30 * 25) {
        const int off = (at - sourceBase_) % 25;
        return off >= 13 && off < 23;
    }
    return false;
}
void SaveDocument::encodeBagBank(QByteArray &buffer, int recordOffset, const QByteArray &ram,
                                 int capacity) const {
    const int bagOff = recordOffset + int(LC_SAVE_BAG_OFFSET);
    if (bagOff < 0 || bagOff + int(LC_SAVE_BAG_BYTES) > buffer.size())
        throw Error("Consumable bag extension bank is outside this save record");
    buffer.replace(bagOff, int(LC_SAVE_BAG_BYTES), QByteArray(int(LC_SAVE_BAG_BYTES), 0));
    for (int s = 0; s < 30; ++s) {
        for (int j = 0; j < 10; ++j) {
            const quint32 hi = (quint32(u8(ram, sourceBase_ + s * 25 + 13 + j)) >> 5) & 7U;
            if (hi)
                save_detail::bagPutBits(buffer, bagOff, (s * 10 + j) * 3, 3, hi);
        }
    }
    for (int i = 0; i < 40; ++i) {
        const quint32 hi = (quint32(u16(ram, 0x193ac0 + i * 4)) >> 6) & 3U;
        if (hi)
            save_detail::bagPutBits(buffer, bagOff + 113, i * 2, 2, hi);
    }
    const int cap = std::clamp(capacity, 40, 254);
    put8(buffer, bagOff + 123, 1);
    put8(buffer, bagOff + 124, quint8(cap));
    for (int i = 40; i < cap; ++i) {
        const int at = save_detail::extraBagOffset + (i - 40) * 4;
        const quint16 id = u16(ram, at);
        if (id > 254)
            throw Error("Consumable ID exceeds the 1..254 custom consumable limit");
        put8(buffer, bagOff + 132 + (i - 40) * 2, quint8(id & 0xFFU));
        put8(buffer, bagOff + 132 + (i - 40) * 2 + 1, u8(ram, at + 3));
    }
}
int SaveDocument::slotSize(int slot) const {
    if (format_ == Format::Pak)
        return (slot >= 0 && slot < pakNotes_.size()) ? pakNotes_[slot].size : 0;
    return int(lc_save_record_size(unsigned(slot), unsigned(slotFormat(slot))));
}
void SaveDocument::clearSuspend() {
    const int at = save_detail::recordOffset(15, batteryFormat_);
    if (compressed_ && !compressedSuspendSize_) {
        compressedSuspendSize_ = int(lc_save_record_size(15, unsigned(batteryFormat_)));
        data_.replace(at, compressedSuspendSize_, QByteArray(compressedSuspendSize_, 0));
        lc_save_record_seal(reinterpret_cast<unsigned char *>(data_.data() + at),
                            unsigned(compressedSuspendSize_), 15, unsigned(batteryFormat_));
    }
    put32(data_, at, 0);
}
QVector<SaveSlot> SaveDocument::saveSlots() const {
    if (!battery())
        return {{-1, "Current state", true, {}}};
    QVector<SaveSlot> result;
    for (int id : allSlotIds()) {
        const bool valid = validSlot(id);
        QString label = format_ == Format::Pak
                            ? QString("Pak Note %1").arg(pakNotes_[id].noteIndex + 1)
                            : (id == 15 ? "Suspend" : QString("Slot %1").arg(id + 1));
        if (valid)
            label += " · " + save_detail::decodeSaveName(
                                 decode(id), save_detail::roster + save_detail::stride, true);
        result.append({id, label, valid, valid ? QString() : "Empty or invalid checksum/roster"});
    }
    return result;
}
void SaveDocument::selectSlot(int slot) {
    if (!battery()) {
        if (slot != -1)
            throw Error("State has no battery slots");
        return;
    }
    if (!validSlot(slot))
        throw Error("Selected save slot is empty or invalid");
    slot_ = slot;
    ram_ = decode(slot);
}
QString SaveDocument::formatName() const {
    if (format_ == Format::Pak)
        return QString("Controller Pak (%1) · %2 layout")
            .arg(!pakNotes_.isEmpty() && pakNotes_.first().pages.isEmpty() ? "raw note" : ".mpk")
            .arg(batteryFormat_ >= 7 ? "consumable bag"
                 : batteryFormat_ >= 4 ? "custom flags"
                 : expanded_ ? "expanded Classes"
                             : "retail");
    if (format_ == Format::Battery)
        return QString("%1 · %2 layout")
            .arg(swapped_ ? "Word-swapped SRAM" : "Native SRAM")
            .arg(batteryFormat_ >= 7 ? "consumable bag + compressed missions"
                 : compressed_ ? "compressed missions"
                 : expanded_ ? "expanded Classes"
                             : "retail");
    return format_ == Format::Ram    ? "Native RDRAM"
           : format_ == Format::Rzip ? "RetroArch RZIP state"
                                     : "Raw libretro state";
}
QString SaveDocument::defaultExtension() const {
    if (format_ == Format::Pak)
        return !pakNotes_.isEmpty() && pakNotes_.first().pages.isEmpty() ? ".pak" : ".mpk";
    return format_ == Format::Battery ? (swapped_ ? ".sra" : ".SaveRAM")
           : format_ == Format::Ram   ? ".bin"
                                      : ".state";
}
SaveChange SaveDocument::planBytes(int at, const QByteArray &replacement) const {
    SaveChange result;
    result.slot = slot_;
    const int width = int(replacement.size());
    if (replacement == ram_.mid(at, width))
        return result;
    auto next = data_;
    int first = at, size = width;
    if (battery()) {
        auto edited = ram_;
        edited.replace(at, width, replacement);
        QVector<bool> mapped(width, false);
        const int recordAt = slotOffset(slot_);
        const int packed = recordAt + 0x2a;
        const bool bagFmt = slotFormat(slot_) >= 7;
        const bool equipFmt = slotFormat(slot_) >= 10;
        const int bagCap = bagCapacity();
        const int eqCap = equipCapacity();
        bool touchedBag = false;
        bool touchedEquip = false;
        for (int i = 0; i < width; ++i) {
            const int addr = at + i;
            if (bagFmt && isBagAddress(addr))
                touchedBag = true;
            if (bagFmt && bagCap > 40 && addr >= save_detail::extraBagOffset &&
                addr < save_detail::extraBagOffset + (bagCap - 40) * 4) {
                const int lane = (addr - save_detail::extraBagOffset) & 3;
                if (lane == 0 || lane == 1 || lane == 3)
                    mapped[i] = true;
            }
            if (equipFmt && isEquipExtraAddress(addr)) {
                touchedEquip = true;
                const int lane = (addr - save_detail::extraEquipOffset) & 3;
                if (lane == 0 || lane == 1 || lane == 3)
                    mapped[i] = true;
            }
        }
        for (const auto &cell : codec_) {
            if (cell.address >= at + width || cell.address + cell.bytes <= at)
                continue;
            const quint32 v = save_detail::number(edited, cell.address, cell.bytes);
            const bool extendedBagId =
                bagFmt && ((cell.bytes == 1 && cell.bits == 5 &&
                            cell.address >= sourceBase_ && cell.address < sourceBase_ + 30 * 25 &&
                            ((cell.address - sourceBase_) % 25) >= 13 &&
                            ((cell.address - sourceBase_) % 25) < 23) ||
                           (cell.bytes == 2 && cell.bits == 6 &&
                            cell.address >= 0x193ac0 && cell.address < 0x193ac0 + 40 * 4 &&
                            ((cell.address - 0x193ac0) & 3) == 0));
            const auto max = extendedBagId ? 254U : (cell.bits == 32 ? 0xffffffffU : (1U << cell.bits) - 1);
            if (!cell.sign && v > max && !movementCacheAddress(cell.address))
                throw Error("Value exceeds its packed-save field width");
            for (int i = std::max(at, cell.address);
                 i < std::min(at + width, cell.address + cell.bytes); ++i)
                mapped[i - at] = true;
            const quint32 packedVal = extendedBagId ? (v & ((1U << cell.bits) - 1)) : v;
            for (int i = 0; i < cell.bits; ++i) {
                const int bit = cell.bit + i, pos = packed + bit / 8, mask = 1 << (7 - bit % 8);
                const auto old = u8(next, pos);
                put8(next, pos,
                     quint8((old & ~mask) | (((packedVal >> (cell.bits - 1 - i)) & 1) ? mask : 0)));
            }
        }
        for (int i = 0; i < width; ++i)
            if (!mapped[i] && replacement[i] != ram_[at + i])
                throw Error("Field byte is not persisted by this save format");
        first = recordAt;
        size = slotSize(slot_);
        if (bagFmt && touchedBag)
            encodeBagBank(next, first, edited, bagCap);
        if (equipFmt && touchedEquip)
            encodeEquipBank(next, first, edited, eqCap);
        syncPreviewHeader(next, first, edited, ram_, false);
        if (!sealSlot(next, slot_))
            throw Error("Cannot sign edited save");
    } else
        next.replace(at, width, replacement);
    return difference(next, first, size);
}
SaveChange SaveDocument::difference(const QByteArray &next, int first, int size) const {
    SaveChange result;
    result.slot = slot_;
    for (int pos = first; pos < first + size;) {
        if (next[pos] == data_[pos]) {
            ++pos;
            continue;
        }
        const int start = pos;
        while (pos < first + size && next[pos] != data_[pos])
            ++pos;
        result.spans.append({start, data_.mid(start, pos - start), next.mid(start, pos - start)});
    }
    return result;
}
void SaveDocument::apply(const SaveChange &change, bool forward) {
    for (const auto &span : change.spans) {
        const auto &expected = forward ? span.before : span.after;
        if (span.offset < 0 || span.before.size() != span.after.size() ||
            data_.mid(span.offset, expected.size()) != expected)
            throw Error("Save edit no longer matches its original bytes");
    }
    auto candidate = *this;
    for (const auto &span : change.spans)
        candidate.data_.replace(span.offset, span.before.size(),
                                forward ? span.after : span.before);
    if (battery()) {
        const int targetSlot = forward ? change.slot : (change.beforeSlot >= 0 ? change.beforeSlot : change.slot);
        candidate.selectSlot(targetSlot);
    } else
        candidate.ram_ = candidate.data_;
    *this = std::move(candidate);
}
QByteArray SaveDocument::serializeStartingArmy() const {
    if (format_ != Format::Battery || (slot_ != 0 && slot_ != 1))
        throw Error("Choose a normal battery slot for the starting army");
    if (slot_ == 0)
        return serialize();
    // Campaign presets always reopen the first normal record.
    auto copy = *this;
    const int at = save_detail::recordOffset(0, batteryFormat_), size = slotSize(0);
    copy.data_.replace(at, size, data_.mid(save_detail::recordOffset(slot_, batteryFormat_), size));
    if (!lc_save_record_seal(reinterpret_cast<unsigned char *>(copy.data_.data() + at),
                             unsigned(size), 0, unsigned(slotFormat(0))))
        throw Error("Cannot prepare the selected starting army slot");
    return copy.serialize();
}
QByteArray SaveDocument::serialize() const {
    if (data_ == originalData_)
        return original_;
    if (format_ == Format::Pak) {
        auto buildPhysicalNote = [&](const PakNote &note) -> QByteArray {
            if (!note.compressed && note.payloadOffset == 0)
                return data_.mid(note.offset, note.rawCapacity);
            QByteArray raw(note.rawCapacity, 0);
            if (note.payloadOffset > 0) {
                raw.replace(0, std::min(int(note.header.size()), note.payloadOffset), note.header);
                if (note.payloadOffset >= 32 && note.offset + 0x10 + 26 <= data_.size())
                    raw.replace(0, 26, data_.mid(note.offset + 0x10, 26));
            }
            if (note.compressed) {
                QVector<quint16> work((LC_SAVE_PACK_WORK_BYTES(unsigned(note.size)) + 1) / 2);
                const auto packed = lc_save_frame_encode(
                    reinterpret_cast<const unsigned char *>(data_.constData() + note.offset),
                    unsigned(note.size),
                    reinterpret_cast<unsigned char *>(raw.data() + note.payloadOffset),
                    unsigned(note.rawCapacity - note.payloadOffset), work.data());
                if (!packed)
                    throw Error("The edited Controller Pak save does not fit in its 25-page note");
            } else {
                const int copyLen =
                    std::min(note.rawCapacity - note.payloadOffset, int(data_.size()) - note.offset);
                raw.replace(note.payloadOffset, copyLen, data_.mid(note.offset, copyLen));
            }
            return raw;
        };
        if (pakNotes_.isEmpty() || pakNotes_.first().pages.isEmpty())
            return pakNotes_.isEmpty() ? data_ : buildPhysicalNote(pakNotes_.first());
        auto out = blob_;
        for (const auto &note : pakNotes_) {
            const auto physical = buildPhysicalNote(note);
            for (int i = 0; i < note.pages.size(); ++i)
                out.replace(note.pages[i] * 256, 256, physical.mid(i * 256, 256));
        }
        return out;
    }
    if (format_ == Format::Battery && compressed_) {
        auto physical = swapped_ ? save_detail::swapWords(original_) : original_;
        const int suspendOffset = save_detail::recordOffset(15, batteryFormat_);
        physical.replace(0, suspendOffset, data_.first(suspendOffset));
        const int size = compressedSuspendSize_;
        if (size && data_.mid(suspendOffset, size) != originalData_.mid(suspendOffset, size)) {
            QVector<quint16> scratch((LC_SAVE_PACK_COMMIT_WORK_BYTES(unsigned(size)) + 1) / 2);
            if (!lc_save_commit_compressed(
                    reinterpret_cast<unsigned char *>(physical.data()), unsigned(physical.size()),
                    reinterpret_cast<const unsigned char *>(data_.constData() + suspendOffset),
                    unsigned(size), reinterpret_cast<unsigned char *>(scratch.data()),
                    unsigned(scratch.size() * 2)))
                throw Error(
                    "The edited mission save does not fit in 32 KB. The existing file has not been "
                    "changed.");
        }
        return swapped_ ? save_detail::swapWords(physical) : physical;
    }
    if (format_ == Format::Battery)
        return swapped_ ? save_detail::swapWords(data_) : data_;
    if (format_ == Format::Ram)
        return data_;
    auto blob = blob_;
    blob.replace(0, data_.size(), save_detail::swapWords(data_));
    if (format_ == Format::State)
        return blob;
    QByteArray out = save_detail::rzipMagic;
    out.resize(20);
    qToLittleEndian(quint32(chunkSize_), out.data() + 8);
    qToLittleEndian(quint64(blob.size()), out.data() + 12);
    for (qsizetype at = 0; at < blob.size(); at += chunkSize_) {
        const auto compressed = qCompress(blob.mid(at, chunkSize_), 6).mid(4);
        QByteArray size(4, 0);
        qToLittleEndian(quint32(compressed.size()), size.data());
        out += size;
        out += compressed;
    }
    return out;
}
bool SaveDocument::hasCustomFlags() const {
    return battery() && slot_ >= 0 && slotFormat(slot_) >= 4;
}
bool SaveDocument::hasConsumableBag() const {
    return battery() && slot_ >= 0 && slotFormat(slot_) >= 7;
}
bool SaveDocument::eventFlag(int index) const {
    if (index < 0 || index >= eventFlagCount())
        throw Error("Story flag index is outside this save's flag bank");
    if (index < 256)
        return (u8(ram_, 0x193686 + index / 8) & (1U << (index % 8))) != 0;
    const int customIdx = index - 256;
    const int at = slotOffset(slot_) + int(LC_SAVE_CUSTOM_FLAG_OFFSET) + customIdx / 8;
    return (u8(data_, at) & (1U << (customIdx % 8))) != 0;
}
SaveChange SaveDocument::planEventFlag(int index, bool value) const {
    if (index < 0 || index >= eventFlagCount())
        throw Error("Story flag index is outside this save's flag bank");
    if (eventFlag(index) == value) {
        SaveChange empty;
        empty.slot = slot_;
        return empty;
    }
    if (index < 256) {
        const int addr = 0x193686 + index / 8;
        const quint8 mask = quint8(1U << (index % 8));
        const quint8 nextByte = value ? quint8(u8(ram_, addr) | mask) : quint8(u8(ram_, addr) & ~mask);
        return planBytes(addr, QByteArray(1, char(nextByte)));
    }
    auto next = data_;
    const int customIdx = index - 256;
    const int at = slotOffset(slot_) + int(LC_SAVE_CUSTOM_FLAG_OFFSET) + customIdx / 8;
    const quint8 mask = quint8(1U << (customIdx % 8));
    put8(next, at, value ? quint8(u8(next, at) | mask) : quint8(u8(next, at) & ~mask));
    if (!sealSlot(next, slot_))
        throw Error("Cannot sign edited save");
    return difference(next, slotOffset(slot_), slotSize(slot_));
}
int SaveDocument::classUnlockCount() const {
    return (battery() && slot_ >= 0 && slotFormat(slot_) >= 1) ? 256 : 88;
}
bool SaveDocument::classUnlocked(int classId) const {
    if (classId < 0 || classId >= classUnlockCount())
        throw Error("Class unlock index is outside this save's discovery bitmap");
    if (battery() && slot_ >= 0 && slotFormat(slot_) >= 1) {
        const int at = slotOffset(slot_) + int(LC_SAVE_NORMAL_BYTES) + classId / 8;
        return (u8(data_, at) & (1U << (classId % 8))) != 0;
    }
    return (u8(ram_, 0x196a76 + classId / 8) & (1U << (classId % 8))) != 0;
}
SaveChange SaveDocument::planClassUnlocked(int classId, bool value) const {
    if (classId < 0 || classId >= classUnlockCount())
        throw Error("Class unlock index is outside this save's discovery bitmap");
    if (classUnlocked(classId) == value) {
        SaveChange empty;
        empty.slot = slot_;
        return empty;
    }
    auto candidate = *this;
    if (classId < 88) {
        const int addr = 0x196a76 + classId / 8;
        const quint8 mask = quint8(1U << (classId % 8));
        const quint8 nextByte = value ? quint8(u8(ram_, addr) | mask) : quint8(u8(ram_, addr) & ~mask);
        candidate.apply(candidate.planBytes(addr, QByteArray(1, char(nextByte))), true);
    }
    if (battery() && slot_ >= 0 && slotFormat(slot_) >= 1) {
        auto next = candidate.data_;
        const int at = slotOffset(slot_) + int(LC_SAVE_NORMAL_BYTES) + classId / 8;
        const quint8 mask = quint8(1U << (classId % 8));
        put8(next, at, value ? quint8(u8(next, at) | mask) : quint8(u8(next, at) & ~mask));
        if (!sealSlot(next, slot_))
            throw Error("Cannot sign edited save");
        return difference(next, slotOffset(slot_), slotSize(slot_));
    }
    return difference(candidate.data_, battery() ? slotOffset(slot_) : 0,
                      battery() ? slotSize(slot_) : int(data_.size()));
}
bool SaveDocument::buriedTreasure(int index) const {
    if (index < 0 || index >= 256)
        throw Error("Buried treasure index must be 0..255");
    return (u8(ram_, 0x196a38 + index / 8) & (1U << (index % 8))) != 0;
}
SaveChange SaveDocument::planBuriedTreasure(int index, bool value) const {
    if (index < 0 || index >= 256)
        throw Error("Buried treasure index must be 0..255");
    const int addr = 0x196a38 + index / 8;
    const quint8 mask = quint8(1U << (index % 8));
    const quint8 nextByte = value ? quint8(u8(ram_, addr) | mask) : quint8(u8(ram_, addr) & ~mask);
    return planBytes(addr, QByteArray(1, char(nextByte)));
}
bool SaveDocument::worldRoadUnlocked(int id) const {
    if (id < 1 || id > 40)
        throw Error("World road ID must be 1..40");
    const int idx = id - 1;
    return (u8(ram_, 0x196a81 + idx / 8) & (1U << (idx % 8))) != 0;
}
SaveChange SaveDocument::planWorldRoadUnlocked(int id, bool unlocked) const {
    if (id < 1 || id > 40)
        throw Error("World road ID must be 1..40");
    const int idx = id - 1;
    const int addr = 0x196a81 + idx / 8;
    const quint8 mask = quint8(1U << (idx % 8));
    const quint8 nextByte = unlocked ? quint8(u8(ram_, addr) | mask) : quint8(u8(ram_, addr) & ~mask);
    return planBytes(addr, QByteArray(1, char(nextByte)));
}
int SaveDocument::worldNodeKind(int id) const {
    if (id < 1 || id > 40)
        throw Error("World node ID must be 1..40");
    const int idx = id - 1;
    return (u8(ram_, 0x196a86 + idx / 4) >> ((idx % 4) * 2)) & 3;
}
SaveChange SaveDocument::planWorldNodeKind(int id, int kind) const {
    if (id < 1 || id > 40 || kind < 0 || kind > 3)
        throw Error("World node ID must be 1..40 and kind must be 0..3");
    const int idx = id - 1;
    const int addr = 0x196a86 + idx / 4;
    const int shift = (idx % 4) * 2;
    const quint8 oldByte = u8(ram_, addr);
    const quint8 nextByte = quint8((oldByte & ~(3U << shift)) | (quint8(kind) << shift));
    return planBytes(addr, QByteArray(1, char(nextByte)));
}
bool SaveDocument::worldMarkerFlag(int id) const {
    if (id < 1 || id > 40)
        throw Error("World marker ID must be 1..40");
    const int idx = id - 1;
    return (u8(ram_, 0x196a93 + idx / 8) & (1U << (idx % 8))) != 0;
}
SaveChange SaveDocument::planWorldMarkerFlag(int id, bool set) const {
    if (id < 1 || id > 40)
        throw Error("World marker ID must be 1..40");
    const int idx = id - 1;
    const int addr = 0x196a93 + idx / 8;
    const quint8 mask = quint8(1U << (idx % 8));
    const quint8 nextByte = set ? quint8(u8(ram_, addr) | mask) : quint8(u8(ram_, addr) & ~mask);
    return planBytes(addr, QByteArray(1, char(nextByte)));
}
int SaveDocument::worldActiveNode() const {
    return u8(ram_, 0x196a9a);
}
SaveChange SaveDocument::planWorldActiveNode(int node) const {
    if (node < 0 || node > 40)
        throw Error("World active node must be 0..40");
    return planBytes(0x196a9a, QByteArray(1, char(node)));
}
QByteArray SaveDocument::optionsBytes() const {
    return ram_.mid(0x0e9c08, 18);
}
SaveChange SaveDocument::planOptionsHalf(int offset, quint16 value) const {
    if (offset != 0 && offset != 2 && offset != 4)
        throw Error("Options halfword offset must be 0, 2, or 4");
    QByteArray rep(2, 0);
    put16(rep, 0, value);
    return planBytes(0x0e9c08 + offset, rep);
}
SaveChange SaveDocument::planOptionsByte(int offset, quint8 value) const {
    if (offset < 6 || offset > 16)
        throw Error("Options byte offset must be 6..16");
    const quint8 maxVal = (offset == 11 || offset == 14) ? 3U : 1U;
    if (value > maxVal)
        throw Error(QString("Option byte +%1 must be 0..%2").arg(offset).arg(maxVal));
    return planBytes(0x0e9c08 + offset, QByteArray(1, char(value)));
}
bool SaveDocument::globalSoundTestUnlocked() const {
    if (!hasGlobalSlot() || data_.size() < 16)
        return false;
    return (u8(data_, 12) & 0x80U) != 0;
}
int SaveDocument::globalLastSavedSlot() const {
    if (!hasGlobalSlot() || data_.size() < 16)
        return 0;
    return (u8(data_, 12) >> 3) & 0x0F;
}
SaveChange SaveDocument::planGlobalOptions(bool soundTest, int lastSavedSlot) const {
    if (!hasGlobalSlot() || data_.size() < 16)
        throw Error("Global Slot 14 options are only available in Battery SRAM files");
    if (lastSavedSlot < 0 || lastSavedSlot > 15)
        throw Error("Last saved slot must be 0..15");
    auto next = data_;
    const quint8 oldByte = u8(next, 12);
    const quint8 newByte = quint8((oldByte & 0x07U) | (soundTest ? 0x80U : 0x00U) |
                                  ((quint8(lastSavedSlot) & 0x0FU) << 3));
    put8(next, 12, newByte);
    if (!lc_save_record_seal(reinterpret_cast<unsigned char *>(next.data()), 16U, 14U, 0U))
        throw Error("Cannot sign Global Slot 14");
    return difference(next, 0, 16);
}
bool SaveDocument::hasSuspendSlot() const {
    return format_ == Format::Battery && validSlot(15);
}
SaveSuspendSummary SaveDocument::suspendSummary() const {
    SaveSuspendSummary out;
    if (!battery()) {
        out.present = true;
        out.liveState = true;
        out.armyHeapPointer = ram_.size() >= 0x196b00 ? u32(ram_, 0x196af8) : 0U;
        if (ram_.size() >= 0x1910f0 + 50 * 0xc0) {
            for (int i = 0; i < 50; ++i) {
                const int at = 0x1910f0 + i * 0xc0;
                const quint16 flags = u16(ram_, at);
                if (!flags)
                    continue;
                SaveSuspendUnit u;
                u.index = i;
                u.flags = flags;
                u.mapCell = u16(ram_, at + 0x08);
                u.homeTile = u16(ram_, at + 0x1c);
                u.unitKind = u8(ram_, at + 0x24);
                u.location = u8(ram_, at + 0x28);
                u.posX = beFloat(ram_, at + 0x40);
                u.posY = beFloat(ram_, at + 0x44);
                u.posZ = beFloat(ram_, at + 0x48);
                u.squadIndex = u8(ram_, at + 0x96);
                u.esetNodeId = u16(ram_, at + 0xa0);
                out.units.append(u);
            }
            out.activeUnitCount = int(out.units.size());
        }
        return out;
    }
    if (!hasSuspendSlot())
        return out;
    const int fmt = slotFormat(15);
    const int normalBytes = fmt >= 10 ? int(LC_SAVE_EQUIP_NORMAL_BYTES)
                            : fmt >= 7 ? int(LC_SAVE_BAG_NORMAL_BYTES)
                            : fmt >= 4 ? int(LC_SAVE_CUSTOM_NORMAL_BYTES)
                            : fmt >= 1 ? int(LC_SAVE_EXPANDED_NORMAL_BYTES)
                                       : int(LC_SAVE_NORMAL_BYTES);
    const int recStart = slotOffset(15);
    const int recSize = slotSize(15);
    const int trailerBytes = fmt >= 7 ? int(LC_SAVE_ENEMY_BAG_BYTES) : 0;
    const int bodySize = recSize - trailerBytes;
    // Standard SuspendPayload sits at +normalBytes + 0xECC and spans 0x23CC bytes.
    // On expanded capacity/large suspends, locate it relative to body end (before any enemy-bag trailer).
    int payloadAt = recStart + normalBytes + 0xECC;
    if (bodySize > normalBytes + 0xECC + 0x23CC)
        payloadAt = recStart + bodySize - 0x23CC;
    if (payloadAt < recStart || payloadAt + 0x23CC > data_.size())
        return out;
    out.present = true;
    for (int i = 0; i < 50; ++i) {
        const int at = payloadAt + 0x28 + i * 0xA8;
        const quint16 flags = u16(data_, at);
        if (!flags)
            continue;
        SaveSuspendUnit u;
        u.index = i;
        u.flags = flags;
        u.mapCell = u16(data_, at + 0x08);
        u.homeTile = u16(data_, at + 0x1c);
        u.unitKind = u8(data_, at + 0x24);
        u.location = u8(data_, at + 0x28);
        u.posX = beFloat(data_, at + 0x40);
        u.posY = beFloat(data_, at + 0x44);
        u.posZ = beFloat(data_, at + 0x48);
        u.squadIndex = u8(data_, at + 0x96);
        u.esetNodeId = u16(data_, at + 0xa0);
        out.units.append(u);
    }
    out.activeUnitCount = int(out.units.size());
    for (int i = 0; i < 16; ++i) {
        const int at = payloadAt + 0x221E + i * 18;
        const quint8 flags = u8(data_, at);
        const quint8 faction = u8(data_, at + 1);
        const quint8 morale = u8(data_, at + 2);
        const quint16 state = u16(data_, at + 4);
        if (!flags && !faction && !morale && !state)
            continue;
        out.towns.append({i, flags, faction, morale, state});
    }
    out.townCount = int(out.towns.size());
    return out;
}
SaveChange SaveDocument::planClearSuspend() const {
    if (!hasSuspendSlot())
        throw Error("No active Suspend slot is present to clear");
    int nextSlot = slot_;
    if (nextSlot == 15) {
        nextSlot = -1;
        for (int candidate : {0, 1}) {
            if (validSlot(candidate)) {
                nextSlot = candidate;
                break;
            }
        }
        if (nextSlot < 0)
            throw Error("Cannot clear Suspend because no other valid normal save slot exists");
    }
    const int at = slotOffset(15);
    SaveChange result;
    result.slot = nextSlot;
    result.beforeSlot = slot_;
    const QByteArray before = data_.mid(at, 4);
    const QByteArray after(4, char(0));
    if (before != after)
        result.spans.append({at, before, after});
    return result;
}
} // namespace lordly
