/*
 * Mission suspend payload
 *
 * A suspended mission stores 50 map units, stage data, roster and control tables and
 * a short tail. mission_suspend_restore_payload expands this buffer into
 * suspend_records_801910F0, suspend_state_801936E8 and the adjacent globals.
 * func_0005b864 collects those fields for saving.
 *
 * To persist another unit field, update SuspendUnitRecord, restore_unit_record and
 * the capture loop together. Changing the count of 50 or the 0xA8 saved stride moves
 * every block after the unit array. Check the count assigned to D_801951A8 and the
 * selection loop in stage_init_or_restore_map_units as well.
 */

#include "common/types.h"
#include "game/map_unit.h"

/* === Saved units and runtime tables === */

/* The payload groups the saved MapUnit fields by width. Runtime pointers are omitted. */
typedef struct {
    /* Sixteen words occupy +0x00 through +0x3F, including the signed location. */
    u32 flags, word_78;
    s32 map_cell;
    u32 word_24, words_58[3];
    s32 home_tile;
    u32 word_6c;
    s32 unit_kind, location;
    u32 words_7c[5];
    /* The 21 floats start at +0x40, with positions and angles stored separately. */
    float pos[3], angle, target_angle;
    float waypoint_pos[3], floats_34[6], dest_pos[3];
    float float_94, float_9c, floats_ac[2];
    /* One halfword at +0x94 and 16 bytes at +0x96 precede two padding bytes. */
    u16 half_b6;
    u8 squad_index, field_20, bytes_90[3], byte_98;
    u8 bytes_b4[2], bytes_b8[2], eset_node_id, bytes_bb[5];
    u8 pad_a6[2];
} SuspendUnitRecord;

/* The stage block in memory includes the two runtime_20 words skipped by the payload. */
typedef struct {
    u8 byte_00;
    u8 pad_01[3];
    float floats_04[5];
    u32 words_18[2];
    u32 runtime_20[2];
    float floats_28[10];
    u32 words_50[10];
    u8 bytes_78[17];
    u8 rows_89[16][10];
    u8 pad_129;
} SuspendStageState;

typedef struct {
    u16 half_00;
    u16 half_02;
    u8 rows_04[16][18];
} SuspendTableState;

typedef struct {
    u8 bytes_00[5];
    u8 pad_05;
    u16 halves_06[16];
    u8 bytes_26[16];
    u8 bytes_36[16];
    u8 bytes_46[16];
} SuspendRosterState;

/* The control byte at +4 is set during restoration. It occupies no payload slot. */
typedef struct {
    u8 bytes_00[4];
    u8 restored_flag;
    u8 bytes_05[8];
    u8 pad_0d;
    u16 halves_0e[8];
    u8 bytes_1e[8];
    u8 byte_26;
    u8 pad_27;
    u16 half_28;
    u8 byte_2a;
    u8 byte_2b;
} SuspendControlState;

typedef struct {
    u16 halves_00[6];
    u8 byte_0c;
    u8 pad_0d[3];
} SuspendTailState;

/* === Payload layout === */

/*
 * Offsets are relative to buffer. The 20 halfwords consume 0x28 bytes. Unit i begins
 * at 0x28 + 0xA8 * i. The last six halfwords end at offset 0x23CC exclusive.
 */
typedef struct {
    u16 header[20];
    SuspendUnitRecord records[50];
    /* The stage portion starts at 0x20F8, immediately after unit 49. */
    u8 byte_20f8;
    u8 pad_20f9[3];
    float floats_20fc[5];
    u32 words_2110[2];
    float floats_2118[10];
    u32 words_2140[10];
    u8 bytes_2168[17];
    u8 rows_2179[16][10];
    u8 pad_2219;
    /* The 16 by 18 table starts at 0x221A and the roster at 0x233E. */
    SuspendTableState table;
    SuspendRosterState roster;
    /*
     * The control fields begin at 0x2394. The tail byte at 0x23BE precedes its six
     * halfwords.
     */
    u8 bytes_2394[4];
    u8 bytes_2398[8];
    u16 halves_23a0[8];
    u8 bytes_23b0[8];
    u8 byte_23b8;
    u8 pad_23b9;
    u16 half_23ba;
    u8 byte_23bc;
    u8 byte_23bd;
    u8 byte_23be;
    u8 pad_23bf;
    u16 halves_23c0[6];
} SuspendPayload;

extern MapUnit suspend_records_801910F0[50];
extern SuspendStageState suspend_state_801936E8;
extern SuspendTableState D_80193812;
extern SuspendRosterState D_80193936;
extern SuspendControlState D_8019398C;
extern SuspendTailState D_801939B8;
extern u16 D_801936B8[20];
extern s32 D_80186FF0;
extern s32 D_801951A8;

/* === Empty entry points === */

/* This entry has no side effects. */
void func_0005aff0(void)
{
}

/* This entry has no side effects. */
void func_0005aff8(void)
{
}

/* This entry has no side effects. */
void func_0005b000(void)
{
}

/* === Restoring mission state === */

/*
 * Expand payload row i into the same slot in the 0xC0 byte MapUnit array. Restore
 * saved fields individually and clear four runtime words.
 */
static inline void restore_unit_record(s32 i, const SuspendPayload *payload)
{
    /*
     * Copy the complete flag word, including moving 0x00040000 and destination
     * present 0x00800000.
     */
    suspend_records_801910F0[i].flags = payload->records[i].flags;
    suspend_records_801910F0[i].word_78 = payload->records[i].word_78;
    suspend_records_801910F0[i].map_cell = payload->records[i].map_cell;
    suspend_records_801910F0[i].word_24 = payload->records[i].word_24;
    suspend_records_801910F0[i].words_58[0] = payload->records[i].words_58[0];
    suspend_records_801910F0[i].words_58[1] = payload->records[i].words_58[1];
    suspend_records_801910F0[i].words_58[2] = payload->records[i].words_58[2];
    suspend_records_801910F0[i].home_tile = payload->records[i].home_tile;
    suspend_records_801910F0[i].word_6c = payload->records[i].word_6c;
    suspend_records_801910F0[i].unit_kind = payload->records[i].unit_kind;
    /* Keep the signed location, including the value -1 for no location. */
    suspend_records_801910F0[i].location = payload->records[i].location;
    suspend_records_801910F0[i].words_7c[0] = payload->records[i].words_7c[0];
    suspend_records_801910F0[i].words_7c[1] = payload->records[i].words_7c[1];
    suspend_records_801910F0[i].words_7c[2] = payload->records[i].words_7c[2];
    suspend_records_801910F0[i].words_7c[3] = payload->records[i].words_7c[3];
    suspend_records_801910F0[i].words_7c[4] = payload->records[i].words_7c[4];

    /*
     * Restore position, heading, waypoint and destination as stored. No path is
     * computed here.
     */
    suspend_records_801910F0[i].pos[0] = payload->records[i].pos[0];
    suspend_records_801910F0[i].pos[1] = payload->records[i].pos[1];
    suspend_records_801910F0[i].pos[2] = payload->records[i].pos[2];
    suspend_records_801910F0[i].angle = payload->records[i].angle;
    suspend_records_801910F0[i].target_angle = payload->records[i].target_angle;
    suspend_records_801910F0[i].waypoint_pos[0] = payload->records[i].waypoint_pos[0];
    suspend_records_801910F0[i].waypoint_pos[1] = payload->records[i].waypoint_pos[1];
    suspend_records_801910F0[i].waypoint_pos[2] = payload->records[i].waypoint_pos[2];
    suspend_records_801910F0[i].floats_34[0] = payload->records[i].floats_34[0];
    suspend_records_801910F0[i].floats_34[1] = payload->records[i].floats_34[1];
    suspend_records_801910F0[i].floats_34[2] = payload->records[i].floats_34[2];
    suspend_records_801910F0[i].floats_34[3] = payload->records[i].floats_34[3];
    suspend_records_801910F0[i].floats_34[4] = payload->records[i].floats_34[4];
    suspend_records_801910F0[i].floats_34[5] = payload->records[i].floats_34[5];
    suspend_records_801910F0[i].dest_pos[0] = payload->records[i].dest_pos[0];
    suspend_records_801910F0[i].dest_pos[1] = payload->records[i].dest_pos[1];
    suspend_records_801910F0[i].dest_pos[2] = payload->records[i].dest_pos[2];
    suspend_records_801910F0[i].float_94 = payload->records[i].float_94;
    suspend_records_801910F0[i].float_9c = payload->records[i].float_9c;
    suspend_records_801910F0[i].floats_ac[0] = payload->records[i].floats_ac[0];
    suspend_records_801910F0[i].floats_ac[1] = payload->records[i].floats_ac[1];

    /*
     * The packed halfword precedes the squad index even though MapUnit places
     * squad_index at +4.
     */
    suspend_records_801910F0[i].half_b6 = payload->records[i].half_b6;
    suspend_records_801910F0[i].squad_index = payload->records[i].squad_index;
    suspend_records_801910F0[i].field_20 = payload->records[i].field_20;
    suspend_records_801910F0[i].bytes_90[0] = payload->records[i].bytes_90[0];
    suspend_records_801910F0[i].bytes_90[1] = payload->records[i].bytes_90[1];
    suspend_records_801910F0[i].bytes_90[2] = payload->records[i].bytes_90[2];
    suspend_records_801910F0[i].byte_98 = payload->records[i].byte_98;
    suspend_records_801910F0[i].bytes_b4[0] = payload->records[i].bytes_b4[0];
    suspend_records_801910F0[i].bytes_b4[1] = payload->records[i].bytes_b4[1];
    suspend_records_801910F0[i].bytes_b8[0] = payload->records[i].bytes_b8[0];
    suspend_records_801910F0[i].bytes_b8[1] = payload->records[i].bytes_b8[1];
    suspend_records_801910F0[i].eset_node_id = payload->records[i].eset_node_id;
    suspend_records_801910F0[i].bytes_bb[0] = payload->records[i].bytes_bb[0];
    suspend_records_801910F0[i].bytes_bb[1] = payload->records[i].bytes_bb[1];
    suspend_records_801910F0[i].bytes_bb[2] = payload->records[i].bytes_bb[2];
    suspend_records_801910F0[i].bytes_bb[3] = payload->records[i].bytes_bb[3];
    suspend_records_801910F0[i].bytes_bb[4] = payload->records[i].bytes_bb[4];

    /*
     * Capture omits these four words. Clear stale values from the previous contents
     * of this slot.
     */
    suspend_records_801910F0[i].runtime_68 = 0;
    suspend_records_801910F0[i].runtime_a0[0] = 0;
    suspend_records_801910F0[i].runtime_a0[1] = 0;
    suspend_records_801910F0[i].runtime_a0[2] = 0;
}

/*
 * Load the fixed layout at buffer into the runtime globals. Set the restored flag,
 * initialize the unit count and unpack every slot, including rows whose active bit is
 * clear. The caller supplies a complete payload.
 */
void mission_suspend_restore_payload(void *buffer)
{
    SuspendPayload *payload = buffer;
    s32 i;
    s32 j;

    /* These three values are assigned on load regardless of the buffer contents. */
    D_80186FF0 = -1;
    D_801951A8 = 50;
    D_8019398C.restored_flag = 1;

    for (i = 0; i < 20; ++i) {
        D_801936B8[i] = payload->header[i];
    }

    /*
     * Subsequent stage initialization can still reinitialize individual units from
     * squads.
     */
    for (i = 0; i < 50; ++i) {
        restore_unit_record(i, payload);
    }

    suspend_state_801936E8.byte_00 = payload->byte_20f8;
    suspend_state_801936E8.floats_04[0] = payload->floats_20fc[0];
    suspend_state_801936E8.floats_04[1] = payload->floats_20fc[1];
    suspend_state_801936E8.floats_04[2] = payload->floats_20fc[2];
    suspend_state_801936E8.floats_04[3] = payload->floats_20fc[3];
    suspend_state_801936E8.floats_04[4] = payload->floats_20fc[4];
    suspend_state_801936E8.words_18[0] = payload->words_2110[0];
    suspend_state_801936E8.words_18[1] = payload->words_2110[1];
    /*
     * After words_18 the saved layout goes straight to floats_28. Supply zeros for
     * the omitted pair.
     */
    suspend_state_801936E8.runtime_20[0] = 0;
    suspend_state_801936E8.runtime_20[1] = 0;
    suspend_state_801936E8.floats_28[0] = payload->floats_2118[0];
    suspend_state_801936E8.floats_28[1] = payload->floats_2118[1];
    suspend_state_801936E8.floats_28[2] = payload->floats_2118[2];
    suspend_state_801936E8.floats_28[3] = payload->floats_2118[3];
    suspend_state_801936E8.floats_28[4] = payload->floats_2118[4];
    suspend_state_801936E8.floats_28[5] = payload->floats_2118[5];
    suspend_state_801936E8.floats_28[6] = payload->floats_2118[6];
    suspend_state_801936E8.floats_28[7] = payload->floats_2118[7];
    suspend_state_801936E8.floats_28[8] = payload->floats_2118[8];
    suspend_state_801936E8.floats_28[9] = payload->floats_2118[9];
    suspend_state_801936E8.words_50[0] = payload->words_2140[0];
    suspend_state_801936E8.words_50[1] = payload->words_2140[1];
    suspend_state_801936E8.words_50[2] = payload->words_2140[2];
    suspend_state_801936E8.words_50[3] = payload->words_2140[3];
    suspend_state_801936E8.words_50[4] = payload->words_2140[4];
    suspend_state_801936E8.words_50[5] = payload->words_2140[5];
    suspend_state_801936E8.words_50[6] = payload->words_2140[6];
    suspend_state_801936E8.words_50[7] = payload->words_2140[7];
    suspend_state_801936E8.words_50[8] = payload->words_2140[8];
    suspend_state_801936E8.words_50[9] = payload->words_2140[9];
    suspend_state_801936E8.bytes_78[0] = payload->bytes_2168[0];
    suspend_state_801936E8.bytes_78[1] = payload->bytes_2168[1];
    suspend_state_801936E8.bytes_78[2] = payload->bytes_2168[2];
    suspend_state_801936E8.bytes_78[3] = payload->bytes_2168[3];
    suspend_state_801936E8.bytes_78[4] = payload->bytes_2168[4];
    suspend_state_801936E8.bytes_78[5] = payload->bytes_2168[5];
    suspend_state_801936E8.bytes_78[6] = payload->bytes_2168[6];
    suspend_state_801936E8.bytes_78[7] = payload->bytes_2168[7];
    suspend_state_801936E8.bytes_78[8] = payload->bytes_2168[8];
    suspend_state_801936E8.bytes_78[9] = payload->bytes_2168[9];
    suspend_state_801936E8.bytes_78[10] = payload->bytes_2168[10];
    suspend_state_801936E8.bytes_78[11] = payload->bytes_2168[11];
    suspend_state_801936E8.bytes_78[12] = payload->bytes_2168[12];
    suspend_state_801936E8.bytes_78[13] = payload->bytes_2168[13];
    suspend_state_801936E8.bytes_78[14] = payload->bytes_2168[14];
    suspend_state_801936E8.bytes_78[15] = payload->bytes_2168[15];
    suspend_state_801936E8.bytes_78[16] = payload->bytes_2168[16];

    /* The first 16 rows are 10 bytes wide. The next table has its own 18 byte stride. */
    for (i = 0; i < 16; ++i) {
        for (j = 0; j < 10; ++j) {
            suspend_state_801936E8.rows_89[i][j] = payload->rows_2179[i][j];
        }
    }

    /* Two header halfwords precede the second set of rows. */
    D_80193812.half_00 = payload->table.half_00;
    D_80193812.half_02 = payload->table.half_02;

    for (i = 0; i < 16; ++i) {
        for (j = 0; j < 18; ++j) {
            D_80193812.rows_04[i][j] = payload->table.rows_04[i][j];
        }
    }

    D_80193936.bytes_00[0] = payload->roster.bytes_00[0];
    D_80193936.bytes_00[1] = payload->roster.bytes_00[1];
    D_80193936.bytes_00[2] = payload->roster.bytes_00[2];
    D_80193936.bytes_00[3] = payload->roster.bytes_00[3];
    D_80193936.bytes_00[4] = payload->roster.bytes_00[4];

    /* Each roster index addresses one halfword and three separate byte columns. */
    for (i = 0; i < 16; ++i) {
        D_80193936.halves_06[i] = payload->roster.halves_06[i];
        D_80193936.bytes_26[i] = payload->roster.bytes_26[i];
        D_80193936.bytes_36[i] = payload->roster.bytes_36[i];
        D_80193936.bytes_46[i] = payload->roster.bytes_46[i];
    }

    /*
     * Control bytes +0 through +3 stop immediately before restored_flag. The eight
     * bytes at +5 are copied below.
     */
    D_8019398C.bytes_00[0] = payload->bytes_2394[0];
    D_8019398C.bytes_00[1] = payload->bytes_2394[1];
    D_8019398C.bytes_00[2] = payload->bytes_2394[2];
    D_8019398C.bytes_00[3] = payload->bytes_2394[3];
    D_8019398C.byte_26 = payload->byte_23b8;
    D_8019398C.half_28 = payload->half_23ba;
    D_8019398C.byte_2a = payload->byte_23bc;
    D_8019398C.byte_2b = payload->byte_23bd;
    D_801939B8.byte_0c = payload->byte_23be;

    for (i = 0; i < 8; ++i) {
        D_8019398C.bytes_05[i] = payload->bytes_2398[i];
        D_8019398C.halves_0e[i] = payload->halves_23a0[i];
        D_8019398C.bytes_1e[i] = payload->bytes_23b0[i];
    }

    /*
     * The tail's byte at +0x0C was restored above from 0x23BE. Only the six halfwords
     * remain.
     */
    for (i = 0; i < 6; ++i) {
        D_801939B8.halves_00[i] = payload->halves_23c0[i];
    }
}

/*
 * Pack the current mission fields into the SuspendPayload at buffer. All 50 slots are
 * serialized. Padding bytes receive no assignments and the runtime reset values have
 * no saved counterparts.
 */
void func_0005b864(void *buffer)
{
    SuspendPayload *payload = buffer;
    s32 i;
    s32 j;

    for (i = 0; i < 20; ++i)
        payload->header[i] = D_801936B8[i];

    /*
     * Pack each unit by field width. Use the same index in both arrays despite their
     * different strides.
     */
    for (i = 0; i < 50; ++i) {
        payload->records[i].flags = suspend_records_801910F0[i].flags;
        payload->records[i].word_78 = suspend_records_801910F0[i].word_78;
        payload->records[i].map_cell = suspend_records_801910F0[i].map_cell;
        payload->records[i].word_24 = suspend_records_801910F0[i].word_24;
        payload->records[i].words_58[0] = suspend_records_801910F0[i].words_58[0];
        payload->records[i].words_58[1] = suspend_records_801910F0[i].words_58[1];
        payload->records[i].words_58[2] = suspend_records_801910F0[i].words_58[2];
        payload->records[i].home_tile = suspend_records_801910F0[i].home_tile;
        payload->records[i].word_6c = suspend_records_801910F0[i].word_6c;
        payload->records[i].unit_kind = suspend_records_801910F0[i].unit_kind;
        payload->records[i].location = suspend_records_801910F0[i].location;
        payload->records[i].words_7c[0] = suspend_records_801910F0[i].words_7c[0];
        payload->records[i].words_7c[1] = suspend_records_801910F0[i].words_7c[1];
        payload->records[i].words_7c[2] = suspend_records_801910F0[i].words_7c[2];
        payload->records[i].words_7c[3] = suspend_records_801910F0[i].words_7c[3];
        payload->records[i].words_7c[4] = suspend_records_801910F0[i].words_7c[4];
        /*
         * The float block retains both the current position and the separate waypoint
         * and destination triples.
         */
        payload->records[i].pos[0] = suspend_records_801910F0[i].pos[0];
        payload->records[i].pos[1] = suspend_records_801910F0[i].pos[1];
        payload->records[i].pos[2] = suspend_records_801910F0[i].pos[2];
        payload->records[i].angle = suspend_records_801910F0[i].angle;
        payload->records[i].target_angle = suspend_records_801910F0[i].target_angle;
        payload->records[i].waypoint_pos[0] = suspend_records_801910F0[i].waypoint_pos[0];
        payload->records[i].waypoint_pos[1] = suspend_records_801910F0[i].waypoint_pos[1];
        payload->records[i].waypoint_pos[2] = suspend_records_801910F0[i].waypoint_pos[2];
        payload->records[i].floats_34[0] = suspend_records_801910F0[i].floats_34[0];
        payload->records[i].floats_34[1] = suspend_records_801910F0[i].floats_34[1];
        payload->records[i].floats_34[2] = suspend_records_801910F0[i].floats_34[2];
        payload->records[i].floats_34[3] = suspend_records_801910F0[i].floats_34[3];
        payload->records[i].floats_34[4] = suspend_records_801910F0[i].floats_34[4];
        payload->records[i].floats_34[5] = suspend_records_801910F0[i].floats_34[5];
        payload->records[i].dest_pos[0] = suspend_records_801910F0[i].dest_pos[0];
        payload->records[i].dest_pos[1] = suspend_records_801910F0[i].dest_pos[1];
        payload->records[i].dest_pos[2] = suspend_records_801910F0[i].dest_pos[2];
        payload->records[i].float_94 = suspend_records_801910F0[i].float_94;
        payload->records[i].float_9c = suspend_records_801910F0[i].float_9c;
        payload->records[i].floats_ac[0] = suspend_records_801910F0[i].floats_ac[0];
        payload->records[i].floats_ac[1] = suspend_records_801910F0[i].floats_ac[1];
        /*
         * After the last float, write half_b6 and the byte fields through saved
         * offset 0xA5.
         */
        payload->records[i].half_b6 = suspend_records_801910F0[i].half_b6;
        payload->records[i].squad_index = suspend_records_801910F0[i].squad_index;
        payload->records[i].field_20 = suspend_records_801910F0[i].field_20;
        payload->records[i].bytes_90[0] = suspend_records_801910F0[i].bytes_90[0];
        payload->records[i].bytes_90[1] = suspend_records_801910F0[i].bytes_90[1];
        payload->records[i].bytes_90[2] = suspend_records_801910F0[i].bytes_90[2];
        payload->records[i].byte_98 = suspend_records_801910F0[i].byte_98;
        payload->records[i].bytes_b4[0] = suspend_records_801910F0[i].bytes_b4[0];
        payload->records[i].bytes_b4[1] = suspend_records_801910F0[i].bytes_b4[1];
        payload->records[i].bytes_b8[0] = suspend_records_801910F0[i].bytes_b8[0];
        payload->records[i].bytes_b8[1] = suspend_records_801910F0[i].bytes_b8[1];
        payload->records[i].eset_node_id = suspend_records_801910F0[i].eset_node_id;
        payload->records[i].bytes_bb[0] = suspend_records_801910F0[i].bytes_bb[0];
        payload->records[i].bytes_bb[1] = suspend_records_801910F0[i].bytes_bb[1];
        payload->records[i].bytes_bb[2] = suspend_records_801910F0[i].bytes_bb[2];
        payload->records[i].bytes_bb[3] = suspend_records_801910F0[i].bytes_bb[3];
        payload->records[i].bytes_bb[4] = suspend_records_801910F0[i].bytes_bb[4];
    }

    /* Stage fields start at 0x20F8 regardless of the number of active units. */
    payload->byte_20f8 = suspend_state_801936E8.byte_00;
    payload->floats_20fc[0] = suspend_state_801936E8.floats_04[0];
    payload->floats_20fc[1] = suspend_state_801936E8.floats_04[1];
    payload->floats_20fc[2] = suspend_state_801936E8.floats_04[2];
    payload->floats_20fc[3] = suspend_state_801936E8.floats_04[3];
    payload->floats_20fc[4] = suspend_state_801936E8.floats_04[4];
    payload->words_2110[0] = suspend_state_801936E8.words_18[0];
    payload->words_2110[1] = suspend_state_801936E8.words_18[1];
    /* Skip runtime_20, placing the ten floats directly after the two saved words. */
    payload->floats_2118[0] = suspend_state_801936E8.floats_28[0];
    payload->floats_2118[1] = suspend_state_801936E8.floats_28[1];
    payload->floats_2118[2] = suspend_state_801936E8.floats_28[2];
    payload->floats_2118[3] = suspend_state_801936E8.floats_28[3];
    payload->floats_2118[4] = suspend_state_801936E8.floats_28[4];
    payload->floats_2118[5] = suspend_state_801936E8.floats_28[5];
    payload->floats_2118[6] = suspend_state_801936E8.floats_28[6];
    payload->floats_2118[7] = suspend_state_801936E8.floats_28[7];
    payload->floats_2118[8] = suspend_state_801936E8.floats_28[8];
    payload->floats_2118[9] = suspend_state_801936E8.floats_28[9];
    payload->words_2140[0] = suspend_state_801936E8.words_50[0];
    payload->words_2140[1] = suspend_state_801936E8.words_50[1];
    payload->words_2140[2] = suspend_state_801936E8.words_50[2];
    payload->words_2140[3] = suspend_state_801936E8.words_50[3];
    payload->words_2140[4] = suspend_state_801936E8.words_50[4];
    payload->words_2140[5] = suspend_state_801936E8.words_50[5];
    payload->words_2140[6] = suspend_state_801936E8.words_50[6];
    payload->words_2140[7] = suspend_state_801936E8.words_50[7];
    payload->words_2140[8] = suspend_state_801936E8.words_50[8];
    payload->words_2140[9] = suspend_state_801936E8.words_50[9];
    payload->bytes_2168[0] = suspend_state_801936E8.bytes_78[0];
    payload->bytes_2168[1] = suspend_state_801936E8.bytes_78[1];
    payload->bytes_2168[2] = suspend_state_801936E8.bytes_78[2];
    payload->bytes_2168[3] = suspend_state_801936E8.bytes_78[3];
    payload->bytes_2168[4] = suspend_state_801936E8.bytes_78[4];
    payload->bytes_2168[5] = suspend_state_801936E8.bytes_78[5];
    payload->bytes_2168[6] = suspend_state_801936E8.bytes_78[6];
    payload->bytes_2168[7] = suspend_state_801936E8.bytes_78[7];
    payload->bytes_2168[8] = suspend_state_801936E8.bytes_78[8];
    payload->bytes_2168[9] = suspend_state_801936E8.bytes_78[9];
    payload->bytes_2168[10] = suspend_state_801936E8.bytes_78[10];
    payload->bytes_2168[11] = suspend_state_801936E8.bytes_78[11];
    payload->bytes_2168[12] = suspend_state_801936E8.bytes_78[12];
    payload->bytes_2168[13] = suspend_state_801936E8.bytes_78[13];
    payload->bytes_2168[14] = suspend_state_801936E8.bytes_78[14];
    payload->bytes_2168[15] = suspend_state_801936E8.bytes_78[15];
    payload->bytes_2168[16] = suspend_state_801936E8.bytes_78[16];

    /* Preserve all 16 rows of each table, using 10 and 18 bytes per row respectively. */
    for (i = 0; i < 16; ++i) {
        for (j = 0; j < 10; ++j)
            payload->rows_2179[i][j] = suspend_state_801936E8.rows_89[i][j];
    }

    payload->table.half_00 = D_80193812.half_00;
    payload->table.half_02 = D_80193812.half_02;

    for (i = 0; i < 16; ++i) {
        for (j = 0; j < 18; ++j)
            payload->table.rows_04[i][j] = D_80193812.rows_04[i][j];
    }

    payload->roster.bytes_00[0] = D_80193936.bytes_00[0];
    payload->roster.bytes_00[1] = D_80193936.bytes_00[1];
    payload->roster.bytes_00[2] = D_80193936.bytes_00[2];
    payload->roster.bytes_00[3] = D_80193936.bytes_00[3];
    payload->roster.bytes_00[4] = D_80193936.bytes_00[4];

    /* Keep each roster column separate so the halfwords start after the pad at +5. */
    for (i = 0; i < 16; ++i) {
        payload->roster.halves_06[i] = D_80193936.halves_06[i];
        payload->roster.bytes_26[i] = D_80193936.bytes_26[i];
        payload->roster.bytes_36[i] = D_80193936.bytes_36[i];
        payload->roster.bytes_46[i] = D_80193936.bytes_46[i];
    }

    /*
     * Omit restored_flag. The control arrays at +5, +0x0E and +0x1E move in the loop
     * below.
     */
    payload->bytes_2394[0] = D_8019398C.bytes_00[0];
    payload->bytes_2394[1] = D_8019398C.bytes_00[1];
    payload->bytes_2394[2] = D_8019398C.bytes_00[2];
    payload->bytes_2394[3] = D_8019398C.bytes_00[3];
    payload->byte_23b8 = D_8019398C.byte_26;
    payload->half_23ba = D_8019398C.half_28;
    payload->byte_23bc = D_8019398C.byte_2a;
    payload->byte_23bd = D_8019398C.byte_2b;
    /*
     * The tail byte comes from a different runtime block than the preceding control
     * bytes.
     */
    payload->byte_23be = D_801939B8.byte_0c;

    for (i = 0; i < 8; ++i) {
        payload->bytes_2398[i] = D_8019398C.bytes_05[i];
        payload->halves_23a0[i] = D_8019398C.halves_0e[i];
        payload->bytes_23b0[i] = D_8019398C.bytes_1e[i];
    }

    /* The final array accounts for the last 12 bytes of the payload. */
    for (i = 0; i < 6; ++i) {
        payload->halves_23c0[i] = D_801939B8.halves_00[i];
    }

}

/* Initial six-column rows unpacked by func_0005ac70. */
typedef struct { u8 rows[8][6]; } PackedRows;
typedef struct { u8 rows[3][6]; } ByteRows;

const PackedRows D_80190EB8 = { {
    { 0, 1, 2, 3, 4, 5 },
    { 0, 1, 2, 3, 4, 5 },
    { 2, 3, 4, 5, 15, 15 },
    { 0, 1, 2, 3, 4, 5 },
    { 0, 1, 2, 3, 4, 5 },
    { 2, 3, 4, 5, 15, 15 },
    { 0, 3, 4, 5, 15, 15 },
    { 0, 3, 4, 5, 15, 15 },
} };
const ByteRows D_80190EE8 = { {
    { 0, 2, 3, 4, 15, 15 },
    { 0, 2, 3, 4, 5, 1 },
    { 0, 7, 6, 9, 8, 1 },
} };
const char D_80190EFC[20] = "Blue Knights";
