#include "engine/save_document_internal.h"
#include "engine/capacity_placement.h"
#include "engine/class_data.h"
#include "engine/game_calendar.h"
#include "engine/item_data.h"
#include "engine/movement_runtime.h"
#include "engine/movement_types.h"
#include "engine/project.h"
#include "game/army/character.h"
#include "game/classes/save_compression.h"
#include "game/classes/save_format.h"
extern "C" {
#include "game/movement/save-cache.h"
}
#include <QtEndian>
#include <QtZlib/zlib.h>
#include <algorithm>
#include <utility>

namespace lordly {
void SaveDocument::readCodec(const Rom &rom) {
    rom.requireSupported();
    if (rom.revision())
        throw Error("Save editing currently requires the US revision-zero ROM");
    // Boot-loader DMA proves 40E80 -> 8016AF80; this is resident data, not the
    // early-boot address delta. Descriptor and command arrays remain ROM inputs.
    constexpr quint32 delta = 0x8012a100;
    int bit = 0, groups = 0;
    for (int at = 0x5d344; u32(rom.bytes(), at); at += 16) {
        if (++groups > 32)
            throw Error("Save descriptor group limit exceeded");
        const auto pointer = u32(rom.bytes(), at), step = u32(rom.bytes(), at + 4),
                   commands = u32(rom.bytes(), at + 8), count = u32(rom.bytes(), at + 12);
        if (pointer < 0x80000000 || pointer >= 0x80400000 || !count || count > 1024 || !step ||
            step > 4096 || quint64(pointer) + quint64(step) * count > 0x80400000 ||
            commands < 0x8016af80 || commands >= 0x80190f10)
            throw Error("Save descriptor points outside its qualified resident range");
        QVector<Cell> fields;
        for (int cmd = int(commands - delta);; cmd += 3) {
            const int width = u8(rom.bytes(), cmd + 1) & 127;
            if (!width)
                break;
            const int bits = u8(rom.bytes(), cmd + 2), off = u8(rom.bytes(), cmd);
            if (fields.size() >= 256 || width > 4 || bits < 1 || bits > width * 8 ||
                off + width > int(step) || cmd + 3 > 0x66e10)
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
    movementOrder_ = MovementTypes::load(rom).priorityBytes();
    derivedMovement_ = MovementPlacement::read(rom).has_value();
    if (derivedMovement_) {
        const auto classes = ClassData::load(rom);
        for (const auto &entry : classes.entries())
            movementRecords_ += entry.record;
    }
    monthLengths_ = rom.bytes().mid(0x5cf00, 15);
    for (auto day : monthLengths_)
        if (quint8(day) < 1 || quint8(day) > 30)
            throw Error("Unrecognized calendar month length");
}
void SaveDocument::setMovementRules(const Project &project) {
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
    lc_save_record_seal(reinterpret_cast<unsigned char *>(result.data_.data() + 16),
                        LC_SAVE_NORMAL_BYTES, 0, 0);
    result = open(project.rom(), result.data_, result.classCount_);
    result.setMovementRules(project);
    result.apply(result.planCreateUnit(1, 5, classes), true);
    return result;
}
SaveDocument SaveDocument::open(const Rom &rom, const QByteArray &bytes, int classCount) {
    if (classCount < 165 || classCount > 256)
        throw Error("Invalid save class catalog");
    SaveDocument result;
    result.original_ = bytes;
    result.classCount_ = classCount;
    const auto capacity = CapacityPlacement::read(rom);
    result.readCodec(capacity ? capacity->canonical(rom) : rom);
    // Capacity canonicalization also unwraps movement hooks. Recover the authored
    // rules from the complete input before decoding its three-bit saved caches.
    if (capacity && MovementPlacement::read(rom)) {
        result.movementOrder_ = MovementTypes::load(rom).priorityBytes();
        result.derivedMovement_ = true;
        result.movementRecords_.clear();
        const auto classes = ClassData::load(rom);
        for (const auto &entry : classes.entries())
            result.movementRecords_ += entry.record;
    }
    if (bytes.size() == 0x8000 || bytes.size() == 0x10000) {
        result.format_ = Format::Battery;
        result.data_ = bytes;
        const auto hasMagic = [](const QByteArray &b) {
            if (b.mid(LC_SAVE_PACK_SUSPEND_OFFSET, 8) == "LC06ZSV1" ||
                b.mid(LC_SAVE_PACK_IMAGE_MARKER, 8) == "LC06SRA2" ||
                b.mid(LC_SAVE_PACK_IMAGE_MARKER, 8) == "LC08SRA4" ||
                b.mid(LC_SAVE_CUSTOM_IMAGE_MARKER, 8) == "LC07SRA3")
                return true;
            for (int at : {0x14, 0x1864, 0x1884, 0x18c4, 0x30b4, 0x30f4, 0x3174})
                if (b.mid(at, 8) == "QuestOG3" || b.mid(at, 8) == "LC05OG3!" ||
                    b.mid(at, 8) == "LC07OG3!")
                    return true;
            return false;
        };
        if (!hasMagic(result.data_)) {
            result.data_ = save_detail::swapWords(bytes);
            result.swapped_ = true;
        }
        if (!hasMagic(result.data_))
            throw Error("No Ogre Battle 64 battery-save signature");
        const int version =
            lc_save_image_version(reinterpret_cast<const unsigned char *>(result.data_.constData()),
                                  unsigned(result.data_.size()));
        if (version < 0)
            throw Error("Incomplete or unrecognized expanded battery-save layout");
        result.expanded_ = version != 0;
        result.batteryFormat_ = version >= 3 ? 4 : int(result.expanded_);
        result.compressed_ = version == 2 || version == 4;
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
    } else {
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
        if (!save_detail::rosterPresent(result.ram_))
            throw Error("No populated roster at the supported runtime address");
    }
    result.originalData_ = result.data_;
    return result;
}
QByteArray SaveDocument::decode(int slot) const {
    QByteArray ram(0x400000, 0);
    const int base = save_detail::recordOffset(slot, batteryFormat_) + 0x2a;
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
    restoreMovementCache(ram);
    return ram;
}
bool SaveDocument::validSlot(int slot) const {
    if (slot == 15 && compressed_ && !compressedSuspendSize_)
        return false;
    const int at = save_detail::recordOffset(slot, batteryFormat_), size = slotSize(slot);
    if (at < 0 || !size || at + size > data_.size())
        return false;
    if (!lc_save_record_valid(reinterpret_cast<const unsigned char *>(data_.constData() + at),
                              unsigned(size), unsigned(slot), unsigned(slotFormat(slot))))
        return false;
    if (u8(data_, at + 12) == 255 || (slot == 15 && !u32(data_, at)))
        return false;
    return save_detail::rosterPresent(decode(slot));
}
int SaveDocument::slotFormat(int slot) const {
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
int SaveDocument::slotSize(int slot) const {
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
    for (int id : {0, 1, 15}) {
        const bool valid = validSlot(id);
        QString label = id == 15 ? "Suspend" : QString("Slot %1").arg(id + 1);
        if (valid)
            label += " — " + save_detail::decodeSaveName(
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
    if (battery())
        return QString("%1 · %2 layout")
            .arg(swapped_ ? "Word-swapped SRAM" : "Native SRAM")
            .arg(compressed_ ? "compressed missions" : expanded_ ? "expanded Classes" : "retail");
    return format_ == Format::Ram    ? "Native RDRAM"
           : format_ == Format::Rzip ? "RetroArch RZIP state"
                                     : "Raw libretro state";
}
QString SaveDocument::defaultExtension() const {
    return battery()                ? (swapped_ ? ".sra" : ".SaveRAM")
           : format_ == Format::Ram ? ".bin"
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
        const int packed = save_detail::recordOffset(slot_, batteryFormat_) + 0x2a;
        for (const auto &cell : codec_) {
            if (cell.address >= at + width || cell.address + cell.bytes <= at)
                continue;
            const quint32 v = save_detail::number(edited, cell.address, cell.bytes);
            const auto max = cell.bits == 32 ? 0xffffffffU : (1U << cell.bits) - 1;
            if (!cell.sign && v > max && !movementCacheAddress(cell.address))
                throw Error("Value exceeds its packed-save field width");
            for (int i = std::max(at, cell.address);
                 i < std::min(at + width, cell.address + cell.bytes); ++i)
                mapped[i - at] = true;
            for (int i = 0; i < cell.bits; ++i) {
                const int bit = cell.bit + i, pos = packed + bit / 8, mask = 1 << (7 - bit % 8);
                const auto old = u8(next, pos);
                put8(next, pos,
                     quint8((old & ~mask) | (((v >> (cell.bits - 1 - i)) & 1) ? mask : 0)));
            }
        }
        for (int i = 0; i < width; ++i)
            if (!mapped[i] && replacement[i] != ram_[at + i])
                throw Error("Field byte is not persisted by this save format");
        first = save_detail::recordOffset(slot_, batteryFormat_);
        size = slotSize(slot_);
        if (!lc_save_record_seal(reinterpret_cast<unsigned char *>(next.data() + first),
                                 unsigned(size), unsigned(slot_), unsigned(slotFormat(slot_))))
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
    if (battery())
        candidate.selectSlot(change.slot);
    else
        candidate.ram_ = candidate.data_;
    *this = std::move(candidate);
}
QByteArray SaveDocument::serializeStartingArmy() const {
    if (!battery() || (slot_ != 0 && slot_ != 1))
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
    if (battery() && compressed_) {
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
    if (battery())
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
} // namespace lordly
