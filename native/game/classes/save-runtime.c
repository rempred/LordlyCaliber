/* Expanded adaptations of the accepted boot_resource_checksum_chain producer
 * (Decomp 8d2787b5, historicalBaselines in accepted/gameplay-imports.json).
 * read_save_record follows 0000581C/00005978/00005A88.
 * write_save_record follows its three copy/dirty-flag services; check_slot
 * follows 00005760. Sizes, signatures and discovery migration are extended.
 * The linker binds existing game services and globals;
 * no desktop path, external Decomp tree, or Expansion Pak address is required.
 */
#include "game/army_records.h"
#include "game/character_record.h"
#include "save_format.h"
#include "save_compression.h"
#ifndef LC_SAVE_RUNTIME_FORMAT
#define LC_SAVE_RUNTIME_FORMAT 1
#endif
#if LC_SAVE_RUNTIME_FORMAT == 3 || LC_SAVE_RUNTIME_FORMAT == 5
#include "capacity-save.h"
#endif
#ifdef LC_CUSTOM_STORY_FLAGS
#define LC_SAVE_NORMAL_FORMAT 4
#define LC_SAVE_RUNTIME_NORMAL_BYTES LC_SAVE_CUSTOM_NORMAL_BYTES
#else
#define LC_SAVE_NORMAL_FORMAT 1
#define LC_SAVE_RUNTIME_NORMAL_BYTES LC_SAVE_EXPANDED_NORMAL_BYTES
#endif
typedef u8 SaveByte;
typedef u32 SaveWord;

/* These offsets belong to serialized records. The game callbacks own the
 * live CharacterRecord56 and SquadRecord arrays and pack them into bits. */
enum {
    SAVE_NORMAL_SLOTS = 2,
    SAVE_OPTIONS = 14,
    SAVE_SUSPEND = 15,
    SAVE_HEADER_BYTES = 12,
    SAVE_SUMMARY_BYTES = 26,
    PAK_HEADER_BYTES = 32,
    SAVE_CALLBACK_COUNT = 13,
    SAVE_COMMIT = 0x37081383U
};
typedef char SaveRosterLayout[PLAYER_CHARACTER_TABLE_COUNT == 100 &&
                              SQUAD_RECORD_COUNT == 30 && SQUAD_MEMBER_SLOT_COUNT == 5 ? 1 : -1];
extern SaveByte *volatile lc_save_cache;
extern volatile SaveByte lc_save_dirty;
extern SaveByte lc_discovery_flags[LC_SAVE_DISCOVERY_BYTES];
extern SaveByte g_unlocked_class_flags[11];
#ifdef LC_CUSTOM_STORY_FLAGS
extern SaveByte lc_custom_story_flags[];
extern const SaveByte lc_custom_story_flags_defaults[];
#endif
void *lc_native_save_alloc(SaveWord size);
void lc_native_sram_io(SaveWord offset, void *data, SaveWord size, SaveWord write);
void save_encode_player_roster(SaveByte *data);
void lc_native_save_free(void *data);
void lc_native_save_cleanup(SaveWord commit);
void save_reset_probe_bits(SaveByte *data);
void save_load_probe_bits(SaveByte *data);
void save_store_probe_bits(SaveByte *data);
void lc_native_clear(void *data, SaveWord size);
typedef void (*SaveCallback)(SaveByte *data);
typedef struct SaveCallbacks {
    SaveCallback init, load, save;
    SaveWord offset;
    SaveCallback quick_load, quick_save;
    SaveWord quick_offset;
} SaveCallbacks;
extern SaveCallbacks lc_save_callbacks[SAVE_CALLBACK_COUNT];

static void copy_save_bytes(SaveByte *to, const SaveByte *from, SaveWord size)
{
    while (size--) *to++ = *from++;
}
static SaveByte *save_cache(void)
{
    SaveWord offset;
    SaveByte *cache = lc_save_cache;
#ifdef LC_CUSTOM_STORY_FLAGS
    SaveByte *scratch;
    int upgraded;
#endif
    if (!cache) {
        cache = (SaveByte *)lc_native_save_alloc(LC_SAVE_IMAGE_BYTES);
        if (!cache) return 0;
        lc_save_cache = cache;
        for (offset = 0; offset < LC_SAVE_IMAGE_BYTES; offset += 256)
            lc_native_sram_io(offset, cache + offset, 256, 0);
    }
    /* Reads normalize only the cached copy. The unchanged native flush routine
     * commits the whole image only after a game write sets its dirty flag.
     */
#ifdef LC_CUSTOM_STORY_FLAGS
    if (lc_save_image_version(cache, LC_SAVE_IMAGE_BYTES) < 3) {
        scratch = (SaveByte *)lc_native_save_alloc(LC_SAVE_UPGRADE_WORK_BYTES);
        if (!scratch) return 0;
        upgraded = lc_save_upgrade_image(cache, LC_SAVE_IMAGE_BYTES, scratch, LC_SAVE_UPGRADE_WORK_BYTES);
        lc_native_save_free(scratch);
        if (!upgraded) return 0;
    }
    if (lc_save_image_version(cache, LC_SAVE_IMAGE_BYTES) < 3) return 0;
#else
    if (!lc_save_expand_image(cache, LC_SAVE_IMAGE_BYTES)) return 0;
#endif
    return cache;
}
static int read_save_record(SaveWord slot, SaveByte *record)
{
    SaveWord size = lc_save_record_size(slot, LC_SAVE_RUNTIME_FORMAT), decoded;
    SaveByte *cache;
    if (!record || !size) return 0;
    cache = save_cache();
    if (!cache) return 0;
    if (slot == SAVE_SUSPEND && (lc_save_image_version(cache, LC_SAVE_IMAGE_BYTES) == 2 || lc_save_image_version(cache, LC_SAVE_IMAGE_BYTES) == 4)) {
        decoded = lc_save_read_compressed(cache, LC_SAVE_IMAGE_BYTES, record, size);
#if LC_SAVE_RUNTIME_FORMAT == 3 || LC_SAVE_RUNTIME_FORMAT == 5
        if (decoded == lc_save_record_size(SAVE_SUSPEND, LC_SAVE_NORMAL_FORMAT))
            return lc_save_expand_capacity(record, size);
#endif
        return decoded == size;
    }
#if LC_SAVE_RUNTIME_FORMAT == 3 || LC_SAVE_RUNTIME_FORMAT == 5
    if (slot == SAVE_SUSPEND) {
        copy_save_bytes(record, cache + lc_save_record_offset(slot, LC_SAVE_NORMAL_FORMAT), lc_save_record_size(SAVE_SUSPEND, LC_SAVE_NORMAL_FORMAT));
        return lc_save_expand_capacity(record, size);
    }
#endif
    copy_save_bytes(record, cache + lc_save_record_offset(slot, LC_SAVE_NORMAL_FORMAT), size);
    return lc_save_record_valid(record, size, slot, LC_SAVE_NORMAL_FORMAT);
}
static int write_save_record(SaveWord slot, const SaveByte *record)
{
    SaveWord size = lc_save_record_size(slot, LC_SAVE_RUNTIME_FORMAT);
    SaveByte *cache, *scratch;
    int result;
    if (!record || !size) return 0;
    cache = save_cache();
    if (!cache) return 0;
    if (slot == SAVE_SUSPEND) {
        scratch = (SaveByte *)lc_native_save_alloc(LC_SAVE_PACK_COMMIT_WORK_BYTES(size));
        if (!scratch) return 0;
        result = lc_save_commit_compressed(cache, LC_SAVE_IMAGE_BYTES, record, size,
                                          scratch, LC_SAVE_PACK_COMMIT_WORK_BYTES(size));
        lc_native_save_free(scratch);
        if (!result) return 0;
        lc_save_dirty = 1;
        return 1;
    }
    copy_save_bytes(cache + lc_save_record_offset(slot, LC_SAVE_NORMAL_FORMAT), record, size);
    lc_save_dirty = 1;
    return 1;
}
int lc_save_read_normal(SaveWord slot, SaveByte *record)
{
    return slot < SAVE_NORMAL_SLOTS ? read_save_record(slot, record) : 0;
}
int lc_save_read_suspend(SaveByte *record) { return read_save_record(SAVE_SUSPEND, record); }
int lc_save_read_options(SaveByte *record) { return read_save_record(SAVE_OPTIONS, record); }
void lc_save_write_normal(SaveWord slot, const SaveByte *record)
{
    if (slot < SAVE_NORMAL_SLOTS) write_save_record(slot, record);
}
int lc_save_write_suspend(const SaveByte *record) { return write_save_record(SAVE_SUSPEND, record); }
void lc_save_write_options(const SaveByte *record) { write_save_record(SAVE_OPTIONS, record); }
void lc_save_copy(SaveByte *record, SaveWord offset, SaveWord size)
{
    SaveByte *cache;
    if (!record || offset > LC_SAVE_IMAGE_BYTES || size > LC_SAVE_IMAGE_BYTES - offset) return;
    cache = save_cache();
    if (cache) copy_save_bytes(record, cache + offset, size);
}
void lc_save_sign(SaveWord slot, SaveByte *record)
{
    lc_save_record_seal(record, lc_save_record_size(slot, LC_SAVE_RUNTIME_FORMAT), slot, LC_SAVE_RUNTIME_FORMAT);
}
void lc_discovery_init(SaveByte *record)
{
    SaveWord i;
    for (i = 0; i < LC_SAVE_DISCOVERY_BYTES; ++i) lc_discovery_flags[i] = 0;
    /* Runs after the original initializer, which establishes the game's initial
     * state and serializes it. Retain its first eleven discovery bytes.
     */
    copy_save_bytes(lc_discovery_flags, g_unlocked_class_flags, sizeof(g_unlocked_class_flags));
    copy_save_bytes(record, lc_discovery_flags, LC_SAVE_DISCOVERY_BYTES);
}
void lc_discovery_load(const SaveByte *record)
{
    copy_save_bytes(lc_discovery_flags, record, LC_SAVE_DISCOVERY_BYTES);
    copy_save_bytes(g_unlocked_class_flags, record, sizeof(g_unlocked_class_flags));
}
void lc_discovery_save(SaveByte *record)
{
    copy_save_bytes(record, lc_discovery_flags, LC_SAVE_DISCOVERY_BYTES);
}
#ifdef LC_CUSTOM_STORY_FLAGS
void lc_custom_flags_init(SaveByte *record)
{
    /* Initializing an unrelated empty slot must not reset the live campaign. */
    copy_save_bytes(record, lc_custom_story_flags_defaults, LC_SAVE_CUSTOM_FLAG_BYTES);
}
void lc_custom_flags_load(const SaveByte *record)
{
    copy_save_bytes(lc_custom_story_flags, record, LC_SAVE_CUSTOM_FLAG_BYTES);
}
void lc_custom_flags_save(SaveByte *record)
{
    copy_save_bytes(record, lc_custom_story_flags, LC_SAVE_CUSTOM_FLAG_BYTES);
}
#endif
void lc_save_main_payload(SaveByte *record)
{
    copy_save_bytes(g_unlocked_class_flags, lc_discovery_flags, sizeof(g_unlocked_class_flags));
    save_encode_player_roster(record);
}
void lc_clear_game_state(void *data, SaveWord size)
{
    SaveWord i;
    lc_native_clear(data, size);
#ifdef LC_CUSTOM_STORY_FLAGS
    copy_save_bytes(lc_custom_story_flags, lc_custom_story_flags_defaults, LC_SAVE_CUSTOM_FLAG_BYTES);
#endif
    for (i = 0; i < LC_SAVE_DISCOVERY_BYTES; ++i) lc_discovery_flags[i] = 0;
}

static SaveWord save_word(const SaveByte *p)
{
    return ((SaveWord)p[0] << 24) | ((SaveWord)p[1] << 16) | ((SaveWord)p[2] << 8) | p[3];
}
static void save_put_word(SaveByte *p, SaveWord value)
{
    p[0] = (SaveByte)(value >> 24); p[1] = (SaveByte)(value >> 16);
    p[2] = (SaveByte)(value >> 8); p[3] = (SaveByte)value;
}
static void clear_save_bytes(SaveByte *p, SaveWord size)
{
    while (size--) *p++ = 0;
}
static void dispatch_save_callbacks(SaveByte *record, SaveWord operation, SaveWord quick)
{
    SaveWord i;
    SaveCallbacks *row;
    SaveCallback callback;
    for (i = 0; i < SAVE_CALLBACK_COUNT; ++i) {
        row = lc_save_callbacks + i;
        callback = quick ? (operation == 1 ? row->quick_load : row->quick_save) :
                   (operation == 0 ? row->init : operation == 1 ? row->load : row->save);
        if (callback) callback(record + (quick ? LC_SAVE_RUNTIME_NORMAL_BYTES + row->quick_offset :
                                                SAVE_HEADER_BYTES + row->offset));
    }
}
/* Original boot initialization treats an image as new only when none of its
 * four signatures is recognized. Check signatures separately from checksums so
 * a damaged slot is repaired individually without erasing its valid neighbors.
 */
int lc_save_headers_missing(void)
{
    SaveByte *cache = save_cache(), *record;
    SaveWord i, slot, a, b;
    if (!cache) return 0; /* Damaged layout: all mutation remains blocked. */
    if ((lc_save_image_version(cache, LC_SAVE_IMAGE_BYTES) == 2 || lc_save_image_version(cache, LC_SAVE_IMAGE_BYTES) == 4)) return 0;
    for (i = 0; i < 4; ++i) {
        slot = i < 2 ? i : i == 2 ? SAVE_SUSPEND : SAVE_OPTIONS;
        record = cache + lc_save_record_offset(slot, LC_SAVE_NORMAL_FORMAT);
        a = save_word(record + 4); b = save_word(record + 8);
        if ((a == (LC_SAVE_NORMAL_FORMAT >= 4 ? 0x4C433037U : 0x4C433035U) && b == 0x4F473321U) ||
            (a == 0x51756573U && b == 0x744F4733U)) return 0;
    }
    return 1;
}
void lc_save_initialize_slot(SaveWord slot)
{
    SaveWord size = lc_save_record_size(slot, LC_SAVE_RUNTIME_FORMAT);
    SaveByte *record, *cache;
    if (!size || !(cache = save_cache())) return;
    if (slot == SAVE_SUSPEND) {
        if ((lc_save_image_version(cache, LC_SAVE_IMAGE_BYTES) == 2 || lc_save_image_version(cache, LC_SAVE_IMAGE_BYTES) == 4)) {
            record = (SaveByte *)lc_native_save_alloc(size);
            if (!record) return;
            /* Preserve a damaged/unsupported compressed save for recovery. */
            if (read_save_record(SAVE_SUSPEND, record)) {
                save_put_word(record, 0);
                write_save_record(SAVE_SUSPEND, record);
            }
            lc_native_save_free(record);
            return;
        }
        /* Clearing suspend changes only its twelve-byte header, as before. */
        record = cache + lc_save_record_offset(slot, LC_SAVE_NORMAL_FORMAT);
        save_put_word(record, 0);
        save_put_word(record + 4, (LC_SAVE_NORMAL_FORMAT >= 4 ? 0x4C433037U : 0x4C433035U)); save_put_word(record + 8, 0x4F473321U);
        lc_save_dirty = 1;
        return;
    }
    record = (SaveByte *)lc_native_save_alloc(size);
    if (!record) return;
    clear_save_bytes(record, size);
    if (slot == SAVE_OPTIONS) save_reset_probe_bits(record + SAVE_HEADER_BYTES);
    else dispatch_save_callbacks(record, 0, 0);
    lc_save_sign(slot, record);
    write_save_record(slot, record);
    lc_native_save_free(record);
}
int lc_save_check_slot(SaveWord slot)
{
    SaveWord size = lc_save_record_size(slot, LC_SAVE_RUNTIME_FORMAT);
    SaveByte *cache = save_cache(), *record;
    int valid;
    if (!cache || !size) return 0;
    if (slot == SAVE_SUSPEND && ((LC_SAVE_RUNTIME_FORMAT == 3 || LC_SAVE_RUNTIME_FORMAT == 5) || (lc_save_image_version(cache, LC_SAVE_IMAGE_BYTES) == 2 || lc_save_image_version(cache, LC_SAVE_IMAGE_BYTES) == 4))) {
        record = (SaveByte *)lc_native_save_alloc(size);
        if (!record) return 0;
        valid = read_save_record(slot, record);
        lc_native_save_free(record);
        return valid;
    }
    valid = lc_save_record_valid(cache + lc_save_record_offset(slot, LC_SAVE_NORMAL_FORMAT), size, slot, LC_SAVE_NORMAL_FORMAT);
    if (!valid) lc_save_initialize_slot(slot);
    return valid;
}
static int save_game_slot(SaveWord slot)
{
    SaveWord size = lc_save_record_size(slot, LC_SAVE_RUNTIME_FORMAT), counter = 0;
    SaveByte *record, *cache;
    int result;
    if (!size || !(cache = save_cache())) return 0;
    if (slot < SAVE_NORMAL_SLOTS) {
        /* The counter comes from the prior record, never recycled heap bytes. */
        if (lc_save_record_valid(cache + lc_save_record_offset(slot, LC_SAVE_NORMAL_FORMAT), size, slot, LC_SAVE_NORMAL_FORMAT))
            counter = save_word(cache + lc_save_record_offset(slot, LC_SAVE_NORMAL_FORMAT) + SAVE_HEADER_BYTES);
        ++counter;
        if (!counter) counter = ~0U;
    }
    record = (SaveByte *)lc_native_save_alloc(size);
    if (!record) return 0;
    clear_save_bytes(record, size);
    if (slot == SAVE_OPTIONS) save_store_probe_bits(record + SAVE_HEADER_BYTES);
    else {
        save_put_word(record + SAVE_HEADER_BYTES, counter);
        dispatch_save_callbacks(record, 2, 0);
        if (slot == SAVE_SUSPEND) dispatch_save_callbacks(record, 2, 1);
    }
    lc_save_sign(slot, record);
    result = write_save_record(slot, record);
    lc_native_save_free(record);
    return result;
}
static void load_game_slot(SaveWord slot)
{
    SaveWord size = lc_save_record_size(slot, LC_SAVE_RUNTIME_FORMAT);
    SaveByte *record;
    if (!size) return;
    record = (SaveByte *)lc_native_save_alloc(size);
    if (!record) return;
    if (read_save_record(slot, record)) {
        if (slot == SAVE_OPTIONS) save_load_probe_bits(record + SAVE_HEADER_BYTES);
        else if (slot != SAVE_SUSPEND || save_word(record)) {
            dispatch_save_callbacks(record, 1, 0);
            if (slot == SAVE_SUSPEND) dispatch_save_callbacks(record, 1, 1);
        }
    }
    lc_native_save_free(record);
}
int lc_save_suspend(void) { return save_game_slot(SAVE_SUSPEND); }
void lc_load_suspend(void) { load_game_slot(SAVE_SUSPEND); }
int lc_save_game(SaveWord slot)
{
    int result = save_game_slot(slot);
    lc_native_save_cleanup(SAVE_COMMIT);
    return result;
}
/* The field-menu continuation uses -3 to exit and -2 to resume gameplay.
 * Its patched call preserves this result instead of unconditionally exiting.
 */
int lc_save_suspend_menu(void) { return lc_save_game(SAVE_SUSPEND) ? 0xFFFDU : 0xFFFEU; }
void lc_load_game(SaveWord slot)
{
    load_game_slot(slot);
    lc_native_save_cleanup(SAVE_COMMIT);
}
SaveByte *lc_save_summary(SaveWord slot)
{
    SaveByte *cache, *record, *summary = 0, *temporary = 0;
    SaveWord size = lc_save_record_size(slot, LC_SAVE_RUNTIME_FORMAT);
    if ((slot < SAVE_NORMAL_SLOTS || slot == SAVE_SUSPEND) && (cache = save_cache())) {
        record = cache + lc_save_record_offset(slot, LC_SAVE_NORMAL_FORMAT);
        if (slot == SAVE_SUSPEND && ((LC_SAVE_RUNTIME_FORMAT == 3 || LC_SAVE_RUNTIME_FORMAT == 5) || (lc_save_image_version(cache, LC_SAVE_IMAGE_BYTES) == 2 || lc_save_image_version(cache, LC_SAVE_IMAGE_BYTES) == 4))) {
            temporary = (SaveByte *)lc_native_save_alloc(size);
            record = temporary;
            if (record && !read_save_record(slot, record)) { lc_native_save_free(record); record = 0; temporary = 0; }
        }
        if (record && lc_save_record_valid(record, size, slot, LC_SAVE_RUNTIME_FORMAT) && save_word(record + (slot == SAVE_SUSPEND ? 0 : SAVE_HEADER_BYTES))) {
            summary = (SaveByte *)lc_native_save_alloc(SAVE_SUMMARY_BYTES);
            if (summary) copy_save_bytes(summary, record + SAVE_HEADER_BYTES + lc_save_callbacks[0].offset, SAVE_SUMMARY_BYTES);
        }
        if (temporary) lc_native_save_free(temporary);
    }
    lc_native_save_cleanup(SAVE_COMMIT);
    return summary;
}
int lc_pak_export(SaveWord slot, SaveByte *file, SaveWord capacity)
{
    SaveByte *cache, *record;
    if (slot >= SAVE_NORMAL_SLOTS || !file || capacity < PAK_HEADER_BYTES + LC_SAVE_RUNTIME_NORMAL_BYTES) return 0;
    cache = save_cache();
    if (!cache) { lc_native_save_cleanup(SAVE_COMMIT); return 0; }
    record = cache + lc_save_record_offset(slot, LC_SAVE_NORMAL_FORMAT);
    if (!lc_save_record_valid(record, LC_SAVE_RUNTIME_NORMAL_BYTES, slot, LC_SAVE_NORMAL_FORMAT)) {
        lc_native_save_cleanup(SAVE_COMMIT); return 0;
    }
    clear_save_bytes(file, capacity);
    copy_save_bytes(file + PAK_HEADER_BYTES, record, LC_SAVE_RUNTIME_NORMAL_BYTES);
    lc_save_pak_encode(file + PAK_HEADER_BYTES, capacity - PAK_HEADER_BYTES, slot);
    copy_save_bytes(file, record + SAVE_HEADER_BYTES + lc_save_callbacks[0].offset, SAVE_SUMMARY_BYTES);
    lc_native_save_cleanup(SAVE_COMMIT);
    return 1;
}
int lc_pak_import(SaveWord slot, const SaveByte *file, SaveWord size)
{
    SaveByte *record;
    SaveWord bytes;
    int valid;
    if (slot >= SAVE_NORMAL_SLOTS || !file || size < PAK_HEADER_BYTES + LC_SAVE_NORMAL_BYTES) return 0;
    bytes = size - PAK_HEADER_BYTES;
    if (bytes > LC_SAVE_RUNTIME_NORMAL_BYTES) bytes = LC_SAVE_RUNTIME_NORMAL_BYTES;
    /* A short expanded record must not be completed with fabricated zeroes. */
    if ((save_word(file + PAK_HEADER_BYTES + 4) == 0x4C433037U && bytes < LC_SAVE_CUSTOM_NORMAL_BYTES) ||
        (save_word(file + PAK_HEADER_BYTES + 4) == 0x4C433035U && bytes < LC_SAVE_EXPANDED_NORMAL_BYTES)) return 0;
    record = (SaveByte *)lc_native_save_alloc(LC_SAVE_RUNTIME_NORMAL_BYTES);
    if (!record) return 0;
    clear_save_bytes(record, LC_SAVE_RUNTIME_NORMAL_BYTES);
    copy_save_bytes(record, file + PAK_HEADER_BYTES, bytes);
    valid = lc_save_pak_decode(record, LC_SAVE_RUNTIME_NORMAL_BYTES, slot);
#ifdef LC_CUSTOM_STORY_FLAGS
    if (valid && save_word(record + 4) == 0x4C433035U)
        valid = lc_save_upgrade_record(record, LC_SAVE_RUNTIME_NORMAL_BYTES, slot, 1);
#endif
    if (valid) {
        valid = write_save_record(slot, record);
    }
    lc_native_save_free(record);
    lc_native_save_cleanup(SAVE_COMMIT);
    return valid;
}
