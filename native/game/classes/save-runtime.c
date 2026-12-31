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
#include "native-services.h"
#ifndef LC_SAVE_RUNTIME_FORMAT
#define LC_SAVE_RUNTIME_FORMAT 1
#endif
#if LC_SAVE_RUNTIME_FORMAT == 3 || LC_SAVE_RUNTIME_FORMAT == 5 || LC_SAVE_RUNTIME_FORMAT == 8 || LC_SAVE_RUNTIME_FORMAT == 11
#include "capacity-save.h"
#endif
#ifdef LC_EQUIP_INV_EXPANDED
#define LC_SAVE_NORMAL_FORMAT 10
#define LC_SAVE_RUNTIME_NORMAL_BYTES LC_SAVE_EQUIP_NORMAL_BYTES
#ifndef LC_EQUIP_INV_CAPACITY
#define LC_EQUIP_INV_CAPACITY 278U
#endif
#ifdef LC_CONSUMABLE_BAG
#ifndef LC_BAG_CAPACITY
#define LC_BAG_CAPACITY 40U
#endif
#endif
#elif defined(LC_CONSUMABLE_BAG)
#define LC_SAVE_NORMAL_FORMAT 7
#define LC_SAVE_RUNTIME_NORMAL_BYTES LC_SAVE_BAG_NORMAL_BYTES
#ifndef LC_BAG_CAPACITY
#define LC_BAG_CAPACITY 40U
#endif
#elif defined(LC_CUSTOM_STORY_FLAGS)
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
#ifdef LC_CONSUMABLE_BAG
typedef struct {
    u16 id;
    u8 assigned;
    u8 count;
} LcBagInventoryEntry;
extern LcBagInventoryEntry lc_item_inventory[];
extern SquadRecord lc_squad_records[];
#endif
#ifdef LC_EQUIP_INV_EXPANDED
typedef struct {
    u16 equipment_id;
    u8 equipped_count;
    u8 total_count;
} LcEquipSaveEntry;
extern LcEquipSaveEntry lc_equipment_inventory[];
#endif
void *lc_native_save_alloc(SaveWord size);
void lc_native_sram_io(SaveWord offset, void *data, SaveWord size, SaveWord write);
void lc_native_save_free(void *data);
void lc_native_save_cleanup(SaveWord commit);
void lc_native_clear(void *data, SaveWord size);
static void lc_svc_save_encode_player_roster(SaveByte *data) {
    ((void (*)(SaveByte *))lc_native_services[LC_NSVC_SAVE_ENCODE_ROSTER])(data);
}
static void lc_svc_save_reset_probe_bits(SaveByte *data) {
    ((void (*)(SaveByte *))lc_native_services[LC_NSVC_SAVE_RESET_PROBE])(data);
}
static void lc_svc_save_load_probe_bits(SaveByte *data) {
    ((void (*)(SaveByte *))lc_native_services[LC_NSVC_SAVE_LOAD_PROBE])(data);
}
static void lc_svc_save_store_probe_bits(SaveByte *data) {
    ((void (*)(SaveByte *))lc_native_services[LC_NSVC_SAVE_STORE_PROBE])(data);
}
static void lc_svc_inventory_recount_equipped(void) {
    ((void (*)(void))lc_native_services[LC_NSVC_INV_RECOUNT_EQUIPPED])();
}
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
#if defined(LC_CUSTOM_STORY_FLAGS) || defined(LC_CONSUMABLE_BAG) || defined(LC_EQUIP_INV_EXPANDED)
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
#ifdef LC_EQUIP_INV_EXPANDED
    if (lc_save_image_version(cache, LC_SAVE_IMAGE_BYTES) < 6) {
        scratch = (SaveByte *)lc_native_save_alloc(LC_SAVE_UPGRADE_WORK_BYTES);
        if (!scratch) return 0;
        upgraded = lc_save_upgrade_equip_image(cache, LC_SAVE_IMAGE_BYTES, scratch, LC_SAVE_UPGRADE_WORK_BYTES);
        lc_native_save_free(scratch);
        if (!upgraded) return 0;
    }
    if (lc_save_image_version(cache, LC_SAVE_IMAGE_BYTES) < 6) return 0;
#elif defined(LC_CONSUMABLE_BAG)
    if (lc_save_image_version(cache, LC_SAVE_IMAGE_BYTES) < 5) {
        scratch = (SaveByte *)lc_native_save_alloc(LC_SAVE_UPGRADE_WORK_BYTES);
        if (!scratch) return 0;
        upgraded = lc_save_upgrade_bag_image(cache, LC_SAVE_IMAGE_BYTES, scratch, LC_SAVE_UPGRADE_WORK_BYTES);
        lc_native_save_free(scratch);
        if (!upgraded) return 0;
    }
    if (lc_save_image_version(cache, LC_SAVE_IMAGE_BYTES) < 5) return 0;
#elif defined(LC_CUSTOM_STORY_FLAGS)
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
    int version;
    if (!record || !size) return 0;
    cache = save_cache();
    if (!cache) return 0;
    version = lc_save_image_version(cache, LC_SAVE_IMAGE_BYTES);
    if (slot == SAVE_SUSPEND && (version == 2 || version == 4 || version == 5 || version == 6)) {
        decoded = lc_save_read_compressed(cache, LC_SAVE_IMAGE_BYTES, record, size);
#if LC_SAVE_RUNTIME_FORMAT == 3 || LC_SAVE_RUNTIME_FORMAT == 5 || LC_SAVE_RUNTIME_FORMAT == 8 || LC_SAVE_RUNTIME_FORMAT == 11
        if (decoded == lc_save_record_size(SAVE_SUSPEND, LC_SAVE_NORMAL_FORMAT))
            return lc_save_expand_capacity(record, size);
#endif
        return decoded == size;
    }
#if LC_SAVE_RUNTIME_FORMAT == 3 || LC_SAVE_RUNTIME_FORMAT == 5 || LC_SAVE_RUNTIME_FORMAT == 8 || LC_SAVE_RUNTIME_FORMAT == 11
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
#ifdef LC_CONSUMABLE_BAG
static void bag_put_bits(SaveByte *buf, SaveWord bit, SaveWord count, SaveWord value)
{
    SaveWord i;
    for (i = 0; i < count; ++i) {
        SaveWord pos = bit + i;
        if ((value >> i) & 1U)
            buf[pos >> 3] |= (SaveByte)(1U << (pos & 7U));
    }
}
static SaveWord bag_get_bits(const SaveByte *buf, SaveWord bit, SaveWord count)
{
    SaveWord i, out = 0;
    for (i = 0; i < count; ++i) {
        SaveWord pos = bit + i;
        if ((buf[pos >> 3] >> (pos & 7U)) & 1U)
            out |= (1U << i);
    }
    return out;
}
void lc_consumable_bag_init(SaveByte *record)
{
    SaveWord i;
    for (i = 0; i < LC_SAVE_BAG_BYTES; ++i) record[i] = 0;
    record[123] = 1;
    record[124] = (SaveByte)LC_BAG_CAPACITY;
}
void lc_consumable_bag_save(SaveByte *record)
{
    SaveWord i, s, j;
    for (i = 0; i < LC_SAVE_BAG_BYTES; ++i) record[i] = 0;
    for (s = 0; s < SQUAD_RECORD_COUNT; ++s) {
        for (j = 0; j < 10; ++j) {
            SaveWord hi = ((SaveWord)lc_squad_records[s].items[j] >> 5) & 7U;
            if (hi) bag_put_bits(record, (s * 10U + j) * 3U, 3U, hi);
        }
    }
    for (i = 0; i < 40; ++i) {
        SaveWord hi = ((SaveWord)lc_item_inventory[i].id >> 6) & 3U;
        if (hi) bag_put_bits(record + 113, i * 2U, 2U, hi);
    }
    record[123] = 1;
    record[124] = (SaveByte)LC_BAG_CAPACITY;
    for (i = 40; i < LC_BAG_CAPACITY; ++i) {
        record[132 + (i - 40U) * 2U] = (SaveByte)(lc_item_inventory[i].id & 0xFFU);
        record[132 + (i - 40U) * 2U + 1U] = lc_item_inventory[i].count;
    }
}
void lc_consumable_bag_load(const SaveByte *record)
{
    SaveWord i, s, j;
    for (i = 40; i < LC_BAG_CAPACITY; ++i) {
        lc_item_inventory[i].id = 0;
        lc_item_inventory[i].assigned = 0;
        lc_item_inventory[i].count = 0;
    }
    if (record[123] == 1) {
        for (s = 0; s < SQUAD_RECORD_COUNT; ++s) {
            for (j = 0; j < 10; ++j) {
                SaveWord hi = bag_get_bits(record, (s * 10U + j) * 3U, 3U);
                lc_squad_records[s].items[j] = (u8)((lc_squad_records[s].items[j] & 0x1FU) | (hi << 5));
            }
        }
        for (i = 0; i < 40; ++i) {
            SaveWord hi = bag_get_bits(record + 113, i * 2U, 2U);
            lc_item_inventory[i].id = (u16)((lc_item_inventory[i].id & 0x3FU) | (hi << 6));
        }
        for (i = 40; i < LC_BAG_CAPACITY; ++i) {
            lc_item_inventory[i].id = (u16)record[132 + (i - 40U) * 2U];
            lc_item_inventory[i].assigned = 0;
            lc_item_inventory[i].count = record[132 + (i - 40U) * 2U + 1U];
        }
    }
    lc_svc_inventory_recount_equipped();
}
#if LC_SAVE_RUNTIME_FORMAT == 3 || LC_SAVE_RUNTIME_FORMAT == 5 || \
    LC_SAVE_RUNTIME_FORMAT == 8 || LC_SAVE_RUNTIME_FORMAT == 11
#define LC_ENEMY_SQUAD_COUNT 30U
#else
#define LC_ENEMY_SQUAD_COUNT 20U
#endif
void lc_enemy_bag_quick_save(SaveByte *record)
{
    SaveWord i, s, j;
    for (i = 0; i < LC_SAVE_ENEMY_BAG_BYTES; ++i) record[i] = 0;
    record[0] = 'L'; record[1] = 'C'; record[2] = 'E'; record[3] = 'B';
    record[4] = 1;
    record[5] = LC_ENEMY_SQUAD_COUNT;
    for (s = 0; s < LC_ENEMY_SQUAD_COUNT; ++s) {
        for (j = 0; j < 10; ++j) {
            SaveWord hi = ((SaveWord)lc_squad_records[30U + s].items[j] >> 5) & 7U;
            if (hi) bag_put_bits(record + 6, (s * 10U + j) * 3U, 3U, hi);
        }
    }
}
void lc_enemy_bag_quick_load(const SaveByte *record)
{
    SaveWord s, j, count;
    if (record[0] != 'L' || record[1] != 'C' || record[2] != 'E' || record[3] != 'B' ||
        record[4] != 1)
        return;
    count = record[5];
    if (count > LC_ENEMY_SQUAD_COUNT) count = LC_ENEMY_SQUAD_COUNT;
    for (s = 0; s < count; ++s) {
        for (j = 0; j < 10; ++j) {
            SaveWord hi = bag_get_bits(record + 6, (s * 10U + j) * 3U, 3U);
            lc_squad_records[30U + s].items[j] =
                (u8)((lc_squad_records[30U + s].items[j] & 0x1FU) | (hi << 5));
        }
    }
}
#endif
#ifdef LC_EQUIP_INV_EXPANDED
void lc_equip_inv_init(SaveByte *record)
{
    SaveWord i;
    for (i = 0; i < LC_SAVE_EQUIP_BYTES; ++i) record[i] = 0;
    record[0] = 1;
    record[2] = (SaveByte)((LC_EQUIP_INV_CAPACITY >> 8) & 0xFFU);
    record[3] = (SaveByte)(LC_EQUIP_INV_CAPACITY & 0xFFU);
}
void lc_equip_inv_save(SaveByte *record)
{
    SaveWord i;
    for (i = 0; i < LC_SAVE_EQUIP_BYTES; ++i) record[i] = 0;
    record[0] = 1;
    record[2] = (SaveByte)((LC_EQUIP_INV_CAPACITY >> 8) & 0xFFU);
    record[3] = (SaveByte)(LC_EQUIP_INV_CAPACITY & 0xFFU);
    for (i = 278; i < LC_EQUIP_INV_CAPACITY; ++i) {
        SaveWord id = ((SaveWord)lc_equipment_inventory[i].equipment_id) & 0x1FFU;
        SaveWord tot = ((SaveWord)lc_equipment_inventory[i].total_count) & 0x7FU;
        SaveWord packed = (id << 7) | tot;
        SaveWord pos = 8U + (i - 278U) * 2U;
        record[pos] = (SaveByte)(packed >> 8);
        record[pos + 1U] = (SaveByte)(packed & 0xFFU);
    }
}
void lc_equip_inv_load(const SaveByte *record)
{
    SaveWord i, savedCap;
    for (i = 278; i < LC_EQUIP_INV_CAPACITY; ++i) {
        lc_equipment_inventory[i].equipment_id = 0;
        lc_equipment_inventory[i].equipped_count = 0;
        lc_equipment_inventory[i].total_count = 0;
    }
    if (record[0] == 1) {
        savedCap = ((SaveWord)record[2] << 8) | record[3];
        if (savedCap > LC_EQUIP_INV_CAPACITY) savedCap = LC_EQUIP_INV_CAPACITY;
        for (i = 278; i < savedCap; ++i) {
            SaveWord pos = 8U + (i - 278U) * 2U;
            SaveWord packed = ((SaveWord)record[pos] << 8) | record[pos + 1U];
            lc_equipment_inventory[i].equipment_id = (u16)(packed >> 7);
            lc_equipment_inventory[i].equipped_count = 0;
            lc_equipment_inventory[i].total_count = (u8)(packed & 0x7FU);
        }
    }
    lc_svc_inventory_recount_equipped();
}
#endif
void lc_save_main_payload(SaveByte *record)
{
    copy_save_bytes(g_unlocked_class_flags, lc_discovery_flags, sizeof(g_unlocked_class_flags));
    lc_svc_save_encode_player_roster(record);
}
void lc_clear_game_state(void *data, SaveWord size)
{
    SaveWord i;
    lc_native_clear(data, size);
#ifdef LC_CUSTOM_STORY_FLAGS
    copy_save_bytes(lc_custom_story_flags, lc_custom_story_flags_defaults, LC_SAVE_CUSTOM_FLAG_BYTES);
#endif
#ifdef LC_CONSUMABLE_BAG
    lc_native_clear(lc_item_inventory, LC_BAG_CAPACITY * 4U);
#endif
#ifdef LC_EQUIP_INV_EXPANDED
    lc_native_clear(lc_equipment_inventory, LC_EQUIP_INV_CAPACITY * 4U);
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
    int version;
    if (!cache) return 0; /* Damaged layout: all mutation remains blocked. */
    version = lc_save_image_version(cache, LC_SAVE_IMAGE_BYTES);
    if (version == 2 || version == 4) return 0;
    if (version == 5 || version == 6) {
        SaveWord suspOff = version == 6 ? LC_SAVE_PACK_EQUIP_SUSPEND_OFFSET : LC_SAVE_PACK_BAG_SUSPEND_OFFSET;
        SaveWord expectSig = version == 6 ? 0x4C433133U : 0x4C433130U;
        if (save_word(cache + suspOff) == 0x4C433036U &&
            save_word(cache + suspOff + 4) == 0x5A535631U) return 0;
        for (i = 0; i < 3; ++i) {
            slot = i < 2 ? i : SAVE_OPTIONS;
            record = cache + lc_save_record_offset(slot, LC_SAVE_NORMAL_FORMAT);
            a = save_word(record + 4); b = save_word(record + 8);
            if ((a == expectSig && b == 0x4F473321U) ||
                (a == 0x51756573U && b == 0x744F4733U)) return 0;
        }
        return 1;
    }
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
    int version;
    if (!size || !(cache = save_cache())) return;
    version = lc_save_image_version(cache, LC_SAVE_IMAGE_BYTES);
    if (slot == SAVE_SUSPEND) {
        if (version == 2 || version == 4 || version == 5 || version == 6) {
            SaveWord suspOff = version == 6 ? LC_SAVE_PACK_EQUIP_SUSPEND_OFFSET : LC_SAVE_PACK_BAG_SUSPEND_OFFSET;
            record = (SaveByte *)lc_native_save_alloc(size);
            if (!record) return;
            if ((version == 5 || version == 6) &&
                !(save_word(cache + suspOff) == 0x4C433036U &&
                  save_word(cache + suspOff + 4) == 0x5A535631U)) {
                clear_save_bytes(record, size);
                lc_save_sign(SAVE_SUSPEND, record);
                save_put_word(record, 0);
                write_save_record(SAVE_SUSPEND, record);
            } else if (read_save_record(SAVE_SUSPEND, record)) {
                /* Preserve a damaged/unsupported compressed save for recovery. */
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
    if (slot == SAVE_OPTIONS) lc_svc_save_reset_probe_bits(record + SAVE_HEADER_BYTES);
    else dispatch_save_callbacks(record, 0, 0);
    lc_save_sign(slot, record);
    write_save_record(slot, record);
    lc_native_save_free(record);
}
int lc_save_check_slot(SaveWord slot)
{
    SaveWord size = lc_save_record_size(slot, LC_SAVE_RUNTIME_FORMAT);
    SaveByte *cache = save_cache(), *record;
    int valid, version;
    if (!cache || !size) return 0;
    version = lc_save_image_version(cache, LC_SAVE_IMAGE_BYTES);
    if (slot == SAVE_SUSPEND && ((LC_SAVE_RUNTIME_FORMAT == 3 || LC_SAVE_RUNTIME_FORMAT == 5 || LC_SAVE_RUNTIME_FORMAT == 8 || LC_SAVE_RUNTIME_FORMAT == 11) || version == 2 || version == 4 || version == 5 || version == 6)) {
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
    if (slot == SAVE_OPTIONS) lc_svc_save_store_probe_bits(record + SAVE_HEADER_BYTES);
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
        if (slot == SAVE_OPTIONS) lc_svc_save_load_probe_bits(record + SAVE_HEADER_BYTES);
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
        int version = lc_save_image_version(cache, LC_SAVE_IMAGE_BYTES);
        record = cache + lc_save_record_offset(slot, LC_SAVE_NORMAL_FORMAT);
        if (slot == SAVE_SUSPEND && ((LC_SAVE_RUNTIME_FORMAT == 3 || LC_SAVE_RUNTIME_FORMAT == 5 || LC_SAVE_RUNTIME_FORMAT == 8 || LC_SAVE_RUNTIME_FORMAT == 11) || version == 2 || version == 4 || version == 5 || version == 6)) {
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
#if defined(LC_CONSUMABLE_BAG) || defined(LC_EQUIP_INV_EXPANDED)
    SaveByte *temp, *work;
    SaveWord packed;
    if (slot >= SAVE_NORMAL_SLOTS || !file || capacity < PAK_HEADER_BYTES + 64U) return 0;
#else
    if (slot >= SAVE_NORMAL_SLOTS || !file || capacity < PAK_HEADER_BYTES + LC_SAVE_RUNTIME_NORMAL_BYTES) return 0;
#endif
    cache = save_cache();
    if (!cache) { lc_native_save_cleanup(SAVE_COMMIT); return 0; }
    record = cache + lc_save_record_offset(slot, LC_SAVE_NORMAL_FORMAT);
    if (!lc_save_record_valid(record, LC_SAVE_RUNTIME_NORMAL_BYTES, slot, LC_SAVE_NORMAL_FORMAT)) {
        lc_native_save_cleanup(SAVE_COMMIT); return 0;
    }
    clear_save_bytes(file, capacity);
#if defined(LC_CONSUMABLE_BAG) || defined(LC_EQUIP_INV_EXPANDED)
    temp = (SaveByte *)lc_native_save_alloc(LC_SAVE_RUNTIME_NORMAL_BYTES);
    work = (SaveByte *)lc_native_save_alloc(LC_SAVE_PACK_WORK_BYTES(LC_SAVE_RUNTIME_NORMAL_BYTES));
    if (!temp || !work) {
        if (work) lc_native_save_free(work);
        if (temp) lc_native_save_free(temp);
        lc_native_save_cleanup(SAVE_COMMIT);
        return 0;
    }
    copy_save_bytes(temp, record, LC_SAVE_RUNTIME_NORMAL_BYTES);
    packed = lc_save_pak_encode(temp, LC_SAVE_RUNTIME_NORMAL_BYTES, slot)
        ? lc_save_frame_encode(temp, LC_SAVE_RUNTIME_NORMAL_BYTES, file + PAK_HEADER_BYTES,
                               capacity - PAK_HEADER_BYTES, (unsigned short *)work)
        : 0U;
    lc_native_save_free(work);
    lc_native_save_free(temp);
    if (!packed) { lc_native_save_cleanup(SAVE_COMMIT); return 0; }
#else
    copy_save_bytes(file + PAK_HEADER_BYTES, record, LC_SAVE_RUNTIME_NORMAL_BYTES);
    lc_save_pak_encode(file + PAK_HEADER_BYTES, capacity - PAK_HEADER_BYTES, slot);
#endif
    copy_save_bytes(file, record + SAVE_HEADER_BYTES + lc_save_callbacks[0].offset, SAVE_SUMMARY_BYTES);
    lc_native_save_cleanup(SAVE_COMMIT);
    return 1;
}
int lc_pak_import(SaveWord slot, const SaveByte *file, SaveWord size)
{
    SaveByte *record;
    SaveWord bytes;
    int valid;
    if (slot >= SAVE_NORMAL_SLOTS || !file || size < PAK_HEADER_BYTES + 64U) return 0;
    bytes = size - PAK_HEADER_BYTES;
    record = (SaveByte *)lc_native_save_alloc(LC_SAVE_RUNTIME_NORMAL_BYTES);
    if (!record) return 0;
    clear_save_bytes(record, LC_SAVE_RUNTIME_NORMAL_BYTES);
    if (save_word(file + PAK_HEADER_BYTES) == 0x4C433036U &&
        save_word(file + PAK_HEADER_BYTES + 4) == 0x5A535631U) {
#if defined(LC_CONSUMABLE_BAG) || defined(LC_EQUIP_INV_EXPANDED)
        SaveWord decoded = lc_save_frame_decode(record, LC_SAVE_RUNTIME_NORMAL_BYTES,
                                                file + PAK_HEADER_BYTES, bytes);
        valid = (decoded == LC_SAVE_BAG_NORMAL_BYTES || decoded == LC_SAVE_EQUIP_NORMAL_BYTES) &&
                lc_save_pak_decode(record, LC_SAVE_RUNTIME_NORMAL_BYTES, slot);
#ifdef LC_EQUIP_INV_EXPANDED
        if (valid && decoded == LC_SAVE_BAG_NORMAL_BYTES)
            valid = lc_save_upgrade_equip_record(record, LC_SAVE_RUNTIME_NORMAL_BYTES, slot, 7);
#else
        if (decoded != LC_SAVE_BAG_NORMAL_BYTES) valid = 0;
#endif
#else
        valid = 0;
#endif
    } else {
        if (bytes < LC_SAVE_NORMAL_BYTES) {
            lc_native_save_free(record);
            lc_native_save_cleanup(SAVE_COMMIT);
            return 0;
        }
        if (bytes > LC_SAVE_RUNTIME_NORMAL_BYTES) bytes = LC_SAVE_RUNTIME_NORMAL_BYTES;
        /* A short expanded record must not be completed with fabricated zeroes. */
        if ((save_word(file + PAK_HEADER_BYTES + 4) == 0x4C433133U && bytes < LC_SAVE_EQUIP_NORMAL_BYTES) ||
            (save_word(file + PAK_HEADER_BYTES + 4) == 0x4C433130U && bytes < LC_SAVE_BAG_NORMAL_BYTES) ||
            (save_word(file + PAK_HEADER_BYTES + 4) == 0x4C433037U && bytes < LC_SAVE_CUSTOM_NORMAL_BYTES) ||
            (save_word(file + PAK_HEADER_BYTES + 4) == 0x4C433035U && bytes < LC_SAVE_EXPANDED_NORMAL_BYTES)) {
            lc_native_save_free(record);
            lc_native_save_cleanup(SAVE_COMMIT);
            return 0;
        }
        copy_save_bytes(record, file + PAK_HEADER_BYTES, bytes);
        valid = lc_save_pak_decode(record, LC_SAVE_RUNTIME_NORMAL_BYTES, slot);
#ifdef LC_EQUIP_INV_EXPANDED
        if (valid) {
            SaveWord sig = save_word(record + 4);
            if (sig == 0x4C433035U)
                valid = lc_save_upgrade_equip_record(record, LC_SAVE_RUNTIME_NORMAL_BYTES, slot, 1);
            else if (sig == 0x4C433037U)
                valid = lc_save_upgrade_equip_record(record, LC_SAVE_RUNTIME_NORMAL_BYTES, slot, 4);
            else if (sig == 0x4C433130U)
                valid = lc_save_upgrade_equip_record(record, LC_SAVE_RUNTIME_NORMAL_BYTES, slot, 7);
        }
#elif defined(LC_CONSUMABLE_BAG)
        if (valid) {
            SaveWord sig = save_word(record + 4);
            if (sig == 0x4C433035U)
                valid = lc_save_upgrade_bag_record(record, LC_SAVE_RUNTIME_NORMAL_BYTES, slot, 1);
            else if (sig == 0x4C433037U)
                valid = lc_save_upgrade_bag_record(record, LC_SAVE_RUNTIME_NORMAL_BYTES, slot, 4);
        }
#elif defined(LC_CUSTOM_STORY_FLAGS)
        if (valid && save_word(record + 4) == 0x4C433035U)
            valid = lc_save_upgrade_record(record, LC_SAVE_RUNTIME_NORMAL_BYTES, slot, 1);
#endif
    }
    if (valid) {
        valid = write_save_record(slot, record);
    }
    lc_native_save_free(record);
    lc_native_save_cleanup(SAVE_COMMIT);
    return valid;
}
