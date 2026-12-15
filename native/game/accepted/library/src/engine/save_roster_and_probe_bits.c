/*
 * Save record fields and roster conversion
 *
 * Bits42 occupies the word at +0x0C of ProbeBitsRecord. Roster saves use D_80187444
 * for 100 player rows of 0x38 bytes each and D_80187618 for 100 scenario rows of 0x34
 * bytes each. Each descriptor controls which bits reach the save buffer. The live row
 * size alone does not determine the packed length.
 *
 * For longer names, check the 16 byte copies in save_encode_player_roster,
 * func_00042dc4, func_00043000 and save_decode_scenario_roster together with the 0x11
 * byte name field and the expansion limits in func_000509f4. Keep roster loop bounds
 * and descriptor counts in sync.
 */

#include "common/bcopy.h"
#include "game/character_record.h"
#include "game/clock420.h"
#include "game/resource_probe_bits.h"
#include "game/army_records.h"
#include "game/cutscene_panel_timestamp.h"
#include "game/battle_clash.h"
#include "game/character_equipment_preview.h"
#include "game/army_org_inventory_menu.h"
#include "game/stage_map_command_data.h"

typedef struct {
    u8 bytes[16];
    s16 field_10;
} Opts42;

/* The boot bitstream cursor stops on a zero field size or a null record base. */
typedef struct BitField {
    u8 offset;
    u8 size;
    u8 bits;
} BitField;

typedef struct BitRecordSet {
    u8 *base;
    int stride;
    BitField *fields;
    unsigned int count;
} BitRecordSet;

extern Opts42 D_800ABD80;
extern Opts42 D_800E9C08;
extern Clock420 D_80196A28;
extern TimeStamp D_80197810[];
extern u16 D_80193678;
extern u8 g_character_roster_order[];
extern u16 g_func_001957D0_normal_slots[];
extern u8 g_func_001957D0_normal_slot_state[];
extern u16 D_801953F4[];
extern u8 g_func_001957D0_special_slot_state[];
extern u32 D_80196A58[];
extern u8 D_80196A38[];
extern u8 D_80197168[];
extern SquadRecord D_801974DE[];

void calendar_init_default_state(void);
extern void boot_bitstream_descriptor_decode(u8 *buffer, BitRecordSet *set);
extern void *resource_alloc(unsigned int size);
extern void *resource_free(void *pointer);
extern void func_000509f4(u8 *bytes, u8 *output);
extern void inventory_recount_equipped(void);
extern void legion_adjust_field_0a_for_save(int value);
extern void func_00042b2c(void *value);
extern void boot_bitstream_descriptor_encode(u8 *buffer, BitRecordSet *set);
extern void func_00050918(u8 *bytes, u8 *record);

void save_encode_player_roster(void *save_buffer);

/* Calendar and display state share the writable span with the save descriptors. */
static u8 s_padding_80186FE4[12] = { 0 };
s32 D_80186FF0 = 0;
static u8 s_padding_80186FF4[11] = { 0 };
u8 D_80186FFF = 0;
u8 D_80187000[16] = { 24, 25, 23, 24, 25, 24, 24, 25, 24, 24, 25, 24, 24, 25, 25, 0 };
u8 D_80187010[16] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31, 0, 0, 0, 0 };
u8 g_high_res_mode = 0;
u8 D_80187021 = 0;
static u8 s_padding_80187024[12] = { 0 };
u8 D_80187030 = 0;
u8 D_80187031 = 0;

static BitField s_fields_player[] = {
    { 0, 1, 8 }, { 1, 1, 8 }, { 2, 1, 8 }, { 3, 1, 8 },
    { 4, 1, 8 }, { 5, 1, 8 }, { 6, 1, 8 }, { 7, 1, 8 },
    { 8, 1, 8 }, { 9, 1, 8 }, { 10, 1, 8 }, { 11, 1, 8 },
    { 12, 1, 8 }, { 17, 1, 8 }, { 18, 1, 8 }, { 19, 1, 7 },
    { 20, 1, 3 }, { 22, 2, 10 }, { 24, 2, 10 }, { 26, 1, 3 },
    { 27, 1, 7 }, { 28, 2, 10 }, { 30, 2, 10 }, { 32, 2, 10 },
    { 34, 2, 10 }, { 36, 2, 10 }, { 38, 2, 10 }, { 40, 1, 7 },
    { 42, 2, 9 }, { 44, 2, 9 }, { 46, 2, 9 }, { 48, 2, 9 },
    { 50, 1, 7 }, { 51, 1, 3 }, { 52, 1, 7 }, { 53, 1, 7 },
    { 54, 1, 7 }, { 55, 1, 7 }, { 0, 0, 0 },
};

static BitField s_fields_squad[] = {
    { 0, 1, 6 }, { 1, 1, 8 }, { 2, 1, 8 }, { 3, 1, 8 },
    { 4, 1, 8 }, { 5, 1, 8 }, { 6, 1, 8 }, { 7, 1, 4 },
    { 8, 1, 4 }, { 9, 1, 4 }, { 10, 1, 4 }, { 11, 1, 4 },
    { 12, 1, 7 }, { 13, 1, 5 }, { 14, 1, 5 }, { 15, 1, 5 },
    { 16, 1, 5 }, { 17, 1, 5 }, { 18, 1, 5 }, { 19, 1, 5 },
    { 20, 1, 5 }, { 21, 1, 5 }, { 22, 1, 5 }, { 23, 1, 3 },
    { 24, 1, 3 }, { 0, 0, 0 },
};

static BitField s_fields_legion[] = {
    { 0, 1, 4 }, { 1, 1, 8 }, { 2, 1, 8 }, { 3, 1, 8 },
    { 4, 1, 8 }, { 5, 1, 8 }, { 6, 1, 8 }, { 7, 1, 2 },
    { 8, 1, 4 }, { 9, 1, 3 }, { 10, 1, 3 }, { 0, 0, 0 },
};

static BitField s_fields_options[] = {
    { 0, 2, 16 }, { 2, 2, 16 }, { 4, 2, 16 }, { 6, 1, 1 },
    { 7, 1, 1 }, { 8, 1, 1 }, { 9, 1, 1 }, { 10, 1, 1 },
    { 11, 1, 2 }, { 12, 1, 1 }, { 13, 1, 1 }, { 14, 1, 2 },
    { 15, 1, 1 }, { 16, 1, 1 }, { 0, 0, 0 },
};

static BitField s_fields_clock[] = {
    { 0, 2, 16 }, { 2, 1, 6 }, { 3, 1, 6 }, { 4, 2, 16 },
    { 6, 1, 6 }, { 7, 1, 6 }, { 8, 2, 12 }, { 10, 1, 4 },
    { 11, 1, 5 }, { 12, 1, 7 }, { 13, 1, 7 }, { 14, 1, 5 },
    { 0, 0, 0 },
};

static BitField s_fields_80197810[] = {
    { 0, 1, 8 }, { 2, 2, 12 }, { 4, 1, 4 }, { 5, 1, 5 },
    { 0, 0, 0 },
};

static BitField s_fields_80193678[] = {
    { 0, 2, 12 }, { 2, 1, 4 }, { 3, 1, 5 }, { 4, 1, 8 },
    { 5, 1, 8 }, { 6, 1, 8 }, { 7, 1, 8 }, { 8, 1, 8 },
    { 9, 1, 8 }, { 10, 1, 8 }, { 11, 1, 8 }, { 12, 1, 8 },
    { 13, 1, 8 }, { 14, 1, 8 }, { 15, 1, 8 }, { 16, 1, 8 },
    { 17, 1, 8 }, { 18, 1, 8 }, { 19, 1, 8 }, { 20, 1, 8 },
    { 21, 1, 8 }, { 22, 1, 8 }, { 23, 1, 8 }, { 24, 1, 8 },
    { 25, 1, 8 }, { 26, 1, 8 }, { 27, 1, 8 }, { 28, 1, 8 },
    { 29, 1, 8 }, { 30, 1, 8 }, { 31, 1, 8 }, { 32, 1, 8 },
    { 33, 1, 8 }, { 34, 1, 8 }, { 35, 1, 8 }, { 36, 1, 8 },
    { 37, 1, 8 }, { 38, 1, 8 }, { 39, 1, 8 }, { 40, 1, 8 },
    { 41, 1, 8 }, { 42, 1, 8 }, { 43, 1, 8 }, { 44, 1, 8 },
    { 45, 1, 8 }, { 46, 1, 8 }, { 47, 1, 8 }, { 48, 1, 8 },
    { 49, 1, 7 }, { 50, 1, 6 }, { 51, 1, 7 }, { 52, 1, 7 },
    { 53, 1, 7 }, { 54, 1, 7 }, { 56, 2, 10 }, { 0, 0, 0 },
};

static BitField s_fields_character_order[] = {
    { 0, 1, 7 }, { 0, 0, 0 },
};

static BitField s_fields_squad_order[] = {
    { 0, 1, 5 }, { 0, 0, 0 },
};

static BitField s_fields_legion_order[] = {
    { 0, 1, 3 }, { 0, 0, 0 },
};

static BitField s_fields_player_pool[] = {
    { 0, 1, 8 }, { 1, 1, 8 }, { 2, 2, 10 }, { 0, 0, 0 },
};

static BitField s_fields_player_hp[] = {
    { 0, 2, 10 }, { 0, 0, 0 },
};

static BitField s_fields_player_status[] = {
    { 0, 1, 3 }, { 0, 0, 0 },
};

static BitField s_fields_scenario_pool[] = {
    { 0, 1, 7 }, { 1, 1, 7 }, { 2, 2, 10 }, { 0, 0, 0 },
};

static BitField s_fields_scenario_hp[] = {
    { 0, 2, 10 }, { 0, 0, 0 },
};

static BitField s_fields_scenario_status[] = {
    { 0, 1, 3 }, { 0, 0, 0 },
};

static BitField s_fields_80196A58[] = {
    { 0, 1, 8 }, { 1, 1, 8 }, { 2, 1, 8 }, { 3, 1, 8 },
    { 4, 1, 8 }, { 5, 1, 8 }, { 6, 1, 8 }, { 7, 1, 8 },
    { 8, 1, 8 }, { 9, 1, 8 }, { 10, 1, 8 }, { 11, 1, 8 },
    { 12, 1, 8 }, { 13, 1, 8 }, { 14, 1, 8 }, { 15, 1, 8 },
    { 16, 1, 8 }, { 17, 1, 8 }, { 20, 4, 31 }, { 24, 2, 14 },
    { 26, 2, 12 }, { 28, 1, 4 }, { 29, 1, 5 }, { 30, 1, 8 },
    { 31, 1, 8 }, { 32, 1, 8 }, { 33, 1, 8 }, { 34, 1, 8 },
    { 35, 1, 8 }, { 36, 1, 8 }, { 37, 1, 8 }, { 38, 1, 8 },
    { 39, 1, 8 }, { 40, 1, 8 }, { 41, 1, 8 }, { 42, 1, 8 },
    { 43, 1, 8 }, { 44, 1, 8 }, { 45, 1, 8 }, { 46, 1, 8 },
    { 47, 1, 8 }, { 48, 1, 8 }, { 49, 1, 8 }, { 50, 1, 8 },
    { 51, 1, 8 }, { 52, 1, 8 }, { 53, 1, 8 }, { 54, 1, 8 },
    { 55, 1, 8 }, { 56, 1, 8 }, { 57, 1, 8 }, { 58, 1, 8 },
    { 59, 1, 8 }, { 60, 1, 8 }, { 61, 1, 8 }, { 62, 1, 8 },
    { 63, 1, 8 }, { 64, 1, 8 }, { 65, 1, 8 }, { 66, 1, 8 },
    { 68, 2, 9 }, { 70, 2, 9 }, { 72, 2, 9 }, { 74, 2, 9 },
    { 76, 1, 8 }, { 77, 1, 1 }, { 78, 1, 3 }, { 79, 1, 8 },
    { 80, 1, 8 }, { 81, 1, 8 }, { 82, 1, 8 }, { 83, 1, 8 },
    { 84, 1, 8 }, { 85, 1, 8 }, { 86, 1, 8 }, { 87, 1, 8 },
    { 88, 1, 8 }, { 89, 1, 8 }, { 90, 1, 8 }, { 91, 1, 8 },
    { 92, 1, 8 }, { 93, 1, 8 }, { 94, 1, 8 }, { 95, 1, 8 },
    { 96, 1, 8 }, { 97, 1, 8 }, { 98, 1, 8 }, { 99, 1, 8 },
    { 100, 1, 8 }, { 101, 1, 8 }, { 102, 1, 8 }, { 103, 1, 8 },
    { 104, 1, 8 }, { 105, 1, 8 }, { 106, 1, 8 }, { 107, 1, 8 },
    { 108, 1, 8 }, { 109, 1, 8 }, { 110, 1, 8 }, { 111, 1, 8 },
    { 112, 1, 8 }, { 113, 1, 8 }, { 114, 1, 8 }, { 115, 1, 8 },
    { 116, 1, 8 }, { 117, 1, 8 }, { 118, 1, 8 }, { 119, 1, 8 },
    { 120, 1, 8 }, { 121, 1, 8 }, { 122, 1, 8 }, { 123, 1, 8 },
    { 124, 1, 8 }, { 125, 1, 8 }, { 126, 1, 8 }, { 127, 1, 8 },
    { 128, 1, 8 }, { 129, 1, 8 }, { 130, 1, 8 }, { 131, 1, 8 },
    { 132, 1, 8 }, { 133, 1, 8 }, { 134, 1, 8 }, { 135, 1, 8 },
    { 136, 1, 8 }, { 137, 1, 8 }, { 138, 1, 8 }, { 139, 1, 8 },
    { 140, 1, 8 }, { 141, 1, 8 }, { 142, 1, 8 }, { 143, 1, 8 },
    { 144, 1, 8 }, { 145, 1, 1 }, { 146, 1, 6 }, { 147, 1, 6 },
    { 0, 0, 0 },
};

static BitField s_fields_items[] = {
    { 0, 2, 6 }, { 3, 1, 7 }, { 0, 0, 0 },
};

static BitField s_fields_equipment[] = {
    { 0, 2, 9 }, { 3, 1, 7 }, { 0, 0, 0 },
};

static BitField s_fields_80196A38[] = {
    { 0, 1, 8 }, { 0, 0, 0 },
};

static BitField s_fields_80197168[] = {
    { 0, 1, 8 }, { 0, 0, 0 },
};

static BitRecordSet D_80187444[] = {
    { (u8 *)&g_player_character_records, 0x38, s_fields_player, 100 },
    { (u8 *)&g_squad_records, 0x19, s_fields_squad, 30 },
    { (u8 *)&g_legion_records, 0x0B, s_fields_legion, 10 },
    { (u8 *)&D_800E9C08, 0x12, s_fields_options, 1 },
    { (u8 *)&D_80196A28, 0x10, s_fields_clock, 1 },
    { (u8 *)&D_80197810, 0x06, s_fields_80197810, 121 },
    { (u8 *)&D_80193678, 0x3A, s_fields_80193678, 1 },
    { (u8 *)&g_character_roster_order, 0x01, s_fields_character_order, 100 },
    { (u8 *)&g_army_squad_order, 0x01, s_fields_squad_order, 30 },
    { (u8 *)&g_army_legion_order, 0x01, s_fields_legion_order, 6 },
    { (u8 *)&g_player_soldier_pool, 0x16C, s_fields_player_pool, 1 },
    { (u8 *)&g_func_001957D0_normal_slots, 0x02, s_fields_player_hp, 120 },
    { (u8 *)&g_func_001957D0_normal_slot_state, 0x01, s_fields_player_status, 120 },
    { (u8 *)&g_scenario_soldier_pool, 0x16C, s_fields_scenario_pool, 1 },
    { (u8 *)&D_801953F4, 0x02, s_fields_scenario_hp, 120 },
    { (u8 *)&g_func_001957D0_special_slot_state, 0x01, s_fields_scenario_status, 120 },
    { (u8 *)&D_80196A58, 0x94, s_fields_80196A58, 1 },
    { (u8 *)&g_item_inventory, 0x04, s_fields_items, 40 },
    { (u8 *)&g_equipment_inventory, 0x04, s_fields_equipment, 278 },
    { (u8 *)&D_80196A38, 0x01, s_fields_80196A38, 32 },
    { (u8 *)&D_80197168, 0x01, s_fields_80197168, 16 },
    { 0, 0, 0, 0 },
};

static BitField s_fields_scenario[] = {
    { 0, 1, 8 }, { 1, 1, 8 }, { 2, 1, 8 }, { 3, 1, 8 },
    { 4, 1, 8 }, { 5, 1, 8 }, { 6, 1, 8 }, { 7, 1, 8 },
    { 8, 1, 8 }, { 9, 1, 8 }, { 10, 1, 8 }, { 11, 1, 8 },
    { 12, 1, 8 }, { 17, 1, 8 }, { 18, 1, 8 }, { 19, 1, 7 },
    { 20, 1, 3 }, { 22, 2, 10 }, { 24, 2, 10 }, { 26, 1, 3 },
    { 27, 1, 7 }, { 28, 2, 10 }, { 30, 2, 10 }, { 32, 2, 10 },
    { 34, 2, 10 }, { 36, 2, 10 }, { 38, 2, 10 }, { 40, 1, 7 },
    { 42, 2, 9 }, { 44, 2, 9 }, { 46, 2, 9 }, { 48, 2, 9 },
    { 50, 1, 7 }, { 51, 1, 3 }, { 0, 0, 0 },
};

static BitField s_fields_location[] = {
    { 28, 2, 16 }, { 0, 0, 0 },
};

static BitRecordSet D_80187618[] = {
    { (u8 *)&g_scenario_character_records, 0x34, s_fields_scenario, 100 },
    { (u8 *)&D_801974DE, 0x19, s_fields_squad, 20 },
    { (u8 *)&D_801951B0, 0x24, s_fields_location, 16 },
    { 0, 0, 0, 0 },
};
static u32 s_padding_80187658[2] = { 0 };

/* === Probe record fields === */

/*
 * Zero flag and mode in both the supplied word and the live bytes. Leave the other 27
 * bits in the word untouched.
 */
void save_reset_probe_bits(Bits42 *bits)
{
    bits->flag = D_80187030 = 0;
    bits->mode = D_80187031 = 0;
}

/* Load the one bit flag and four bit mode from bits into their live bytes. */
void save_load_probe_bits(Bits42 *bits)
{
    D_80187030 = bits->flag;
    D_80187031 = bits->mode;
}

/*
 * Pack the low bit of D_80187030 and low four bits of D_80187031 into bits. The other
 * record bits and the live values survive the write.
 */
void save_store_probe_bits(Bits42 *bits)
{
    bits->flag = D_80187030;
    bits->mode = D_80187031;
}

/* === Player roster === */

/* Copy the save options before encoding the 0x38-byte character table. */
void save_init_options_and_encode_player_roster(void *save_buffer)
{
    /*
     * Reset the calendar, chaos frame and play time before saving the current player
     * rows.
     */
    calendar_init_default_state();
    /* Copy all of Opts42, including the halfword after its first 16 bytes. */
    D_800E9C08 = D_800ABD80;
    save_encode_player_roster(save_buffer);
}

/* Decode the 56-byte character table from the save buffer and expand its names. */
void func_00042dc4(u8 *save_buffer)
{
    u8 *encoded_name;
    int record_index;
    CharacterRecord56 *record;

    /* Decode into the live player array without first clearing the 100 rows. */
    boot_bitstream_descriptor_decode(save_buffer, D_80187444);
    encoded_name = resource_alloc(16);
    for (record_index = 0, record = g_player_character_records; record_index < PLAYER_CHARACTER_TABLE_COUNT; record_index++, record++) {
        /*
         * The name starts at offset zero. Reuse one scratch copy so expansion cannot
         * overwrite unread input. The decoder reads up to 0xFF and terminates the
         * expanded name with zero.
         */
        bcopy(record, encoded_name, 16);
        func_000509f4(encoded_name, record->record.name);
    }
    resource_free(encoded_name);
    /*
     * Recount inventory assignments, add 5 back to field_0A in each of the ten
     * legions and restore OS time from D_80196A28.
     */
    inventory_recount_equipped();
    legion_adjust_field_0a_for_save(1);
    func_00042b2c(&D_80196A28);
}

/* Encode the 56-byte character table, then restore the live names. */
void save_encode_player_roster(void *save_buffer)
{
    u8 **saved_names;
    int record_index;

    /*
     * Direction 0 subtracts 5 from each legion field_0A. Direction 1 adds it back
     * after encoding.
     */
    legion_adjust_field_0a_for_save(0);
    saved_names = resource_alloc(PLAYER_CHARACTER_TABLE_COUNT * sizeof(*saved_names));
    for (record_index = 0; record_index < PLAYER_CHARACTER_TABLE_COUNT; record_index++) {
        /*
         * The 16 byte backup must contain the terminating zero. func_00050918 scans
         * to that zero and emits a name ending in 0xFF.
         */
        saved_names[record_index] = resource_alloc(16);
        bcopy(&g_player_character_records[record_index], saved_names[record_index], 16);
        func_00050918(saved_names[record_index], g_player_character_records[record_index].record.name);
    }
    /* All rows must hold converted names when the single descriptor pass reads them. */
    boot_bitstream_descriptor_encode(save_buffer, D_80187444);
    for (record_index = 0; record_index < PLAYER_CHARACTER_TABLE_COUNT; record_index++) {
        /* Restore only offsets 0 through 15 of each 17 byte live name. */
        bcopy(saved_names[record_index], &g_player_character_records[record_index], 16);
        resource_free(saved_names[record_index]);
    }
    resource_free(saved_names);
    legion_adjust_field_0a_for_save(1);
}

/* === Scenario roster === */

/* Decode the 52-byte character table from the save buffer and expand its names. */
void save_decode_scenario_roster(u8 *save_buffer)
{
    u8 *encoded_name;
    int record_index;
    CharacterRecord *record;

    record = g_scenario_character_records;
    /* Clear all 0x1450 live bytes, including rows 0 and 99, before unpacking. */
    bzero(record, 100 * sizeof(*record));
    boot_bitstream_descriptor_decode(save_buffer, D_80187618);
    encoded_name = resource_alloc(16);
    for (record_index = 0; record_index < 100; record_index++, record++) {
        /*
         * Below code 0x30 the decoder emits a five character token only while output
         * length is below 8. Other codes need room under the 13 character limit.
         */
        bcopy(record, encoded_name, 16);
        func_000509f4(encoded_name, record->name);
    }
    resource_free(encoded_name);
}

/* Encode the 52-byte character table, then restore the live names. */
void func_00043000(void *save_buffer)
{
    u8 **saved_names;
    int record_index;

    /* The scenario path uses 100 backups and omits the player legion adjustments. */
    saved_names = resource_alloc(100 * sizeof(*saved_names));
    for (record_index = 0; record_index < 100; record_index++) {
        saved_names[record_index] = resource_alloc(16);
        bcopy(&g_scenario_character_records[record_index], saved_names[record_index], 16);
        func_00050918(saved_names[record_index], g_scenario_character_records[record_index].name);
    }
    /* Write the whole roster to save_buffer while every name is in its compact form. */
    boot_bitstream_descriptor_encode(save_buffer, D_80187618);
    for (record_index = 0; record_index < 100; record_index++) {
        /* Copy from each backup into its row before freeing that backup. */
        bcopy(saved_names[record_index], &g_scenario_character_records[record_index], 16);
        resource_free(saved_names[record_index]);
    }
    resource_free(saved_names);
}
