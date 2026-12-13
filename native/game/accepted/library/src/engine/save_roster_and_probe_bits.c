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

typedef struct {
    u8 bytes[16];
    s16 field_10;
} Opts42;

typedef struct BitRecordSet BitRecordSet;

extern u8 D_80187030;
extern u8 D_80187031;
extern Opts42 D_800ABD80;
extern Opts42 D_800E9C08;
extern BitRecordSet D_80187444;
extern Clock420 D_80196A28;
extern BitRecordSet D_80187618;

void calendar_init_default_state(void);
extern void boot_bitstream_descriptor_decode(u8 *buffer, BitRecordSet *set);
extern void *func_00001330(unsigned int size);
extern void *func_000016C4(void *pointer);
extern void func_000509f4(u8 *bytes, u8 *output);
extern void func_8016B774(void);
extern void func_8016BA10(int value);
extern void func_8016CC2C(void *value);
extern void boot_bitstream_descriptor_encode(u8 *buffer, BitRecordSet *set);
extern void func_00050918(u8 *bytes, u8 *record);
extern void func_80093380(void *destination, int size);

void save_encode_player_roster(void *save_buffer);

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
    boot_bitstream_descriptor_decode(save_buffer, &D_80187444);
    encoded_name = func_00001330(16);
    for (record_index = 0, record = g_player_character_records; record_index < PLAYER_CHARACTER_TABLE_COUNT; record_index++, record++) {
        /*
         * The name starts at offset zero. Reuse one scratch copy so expansion cannot
         * overwrite unread input. The decoder reads up to 0xFF and terminates the
         * expanded name with zero.
         */
        func_00023460(record, encoded_name, 16);
        func_000509f4(encoded_name, record->record.name);
    }
    func_000016C4(encoded_name);
    /*
     * Recount inventory assignments, add 5 back to field_0A in each of the ten
     * legions and restore OS time from D_80196A28.
     */
    func_8016B774();
    func_8016BA10(1);
    func_8016CC2C(&D_80196A28);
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
    func_8016BA10(0);
    saved_names = func_00001330(PLAYER_CHARACTER_TABLE_COUNT * sizeof(*saved_names));
    for (record_index = 0; record_index < PLAYER_CHARACTER_TABLE_COUNT; record_index++) {
        /*
         * The 16 byte backup must contain the terminating zero. func_00050918 scans
         * to that zero and emits a name ending in 0xFF.
         */
        saved_names[record_index] = func_00001330(16);
        func_00023460(&g_player_character_records[record_index], saved_names[record_index], 16);
        func_00050918(saved_names[record_index], g_player_character_records[record_index].record.name);
    }
    /* All rows must hold converted names when the single descriptor pass reads them. */
    boot_bitstream_descriptor_encode(save_buffer, &D_80187444);
    for (record_index = 0; record_index < PLAYER_CHARACTER_TABLE_COUNT; record_index++) {
        /* Restore only offsets 0 through 15 of each 17 byte live name. */
        func_00023460(saved_names[record_index], &g_player_character_records[record_index], 16);
        func_000016C4(saved_names[record_index]);
    }
    func_000016C4(saved_names);
    func_8016BA10(1);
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
    func_80093380(record, 100 * sizeof(*record));
    boot_bitstream_descriptor_decode(save_buffer, &D_80187618);
    encoded_name = func_00001330(16);
    for (record_index = 0; record_index < 100; record_index++, record++) {
        /*
         * Below code 0x30 the decoder emits a five character token only while output
         * length is below 8. Other codes need room under the 13 character limit.
         */
        func_00023460(record, encoded_name, 16);
        func_000509f4(encoded_name, record->name);
    }
    func_000016C4(encoded_name);
}

/* Encode the 52-byte character table, then restore the live names. */
void func_00043000(void *save_buffer)
{
    u8 **saved_names;
    int record_index;

    /* The scenario path uses 100 backups and omits the player legion adjustments. */
    saved_names = func_00001330(100 * sizeof(*saved_names));
    for (record_index = 0; record_index < 100; record_index++) {
        saved_names[record_index] = func_00001330(16);
        func_00023460(&g_scenario_character_records[record_index], saved_names[record_index], 16);
        func_00050918(saved_names[record_index], g_scenario_character_records[record_index].name);
    }
    /* Write the whole roster to save_buffer while every name is in its compact form. */
    boot_bitstream_descriptor_encode(save_buffer, &D_80187618);
    for (record_index = 0; record_index < 100; record_index++) {
        /* Copy from each backup into its row before freeing that backup. */
        func_00023460(saved_names[record_index], &g_scenario_character_records[record_index], 16);
        func_000016C4(saved_names[record_index]);
    }
    func_000016C4(saved_names);
}
