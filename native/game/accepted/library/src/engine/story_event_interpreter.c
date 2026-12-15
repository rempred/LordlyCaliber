/*
 * Story instructions, inventory access and script selection
 *
 * story_event_run_program reads two byte instructions. Its eight local words and
 * shared stack live in EventFrame. The context D_80197B00 holds the cursor, active
 * and saved masks, program pointers and result across calls. Scene ID and request
 * code occupy adjacent halfwords at D_8018F1A0 and D_8018F1A2.
 *
 * To change a scene transition, check story_event_map_scene_request and opcodes 0x10,
 * 0x11 and 0x13. Edit 0x15 for dated event ordering, 0x16 for roster requests, 0x22
 * for class choices and 0x2D and 0x2E for goth tests and changes. func_00047a94
 * chooses groups while story_event_run_world_map_entry selects a map script directly.
 */

#include "common/bcopy.h"
#include "game/story_scene_request.h"
#include "common/types.h"
#include "game/army_org_inventory_menu.h"
#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/cutscene_panel_timestamp.h"
#include "game/story_event.h"

typedef s32 (*EventReadFn)(s32, s32);
typedef void (*EventWriteFn)(s32, s32, s32);
typedef void (*EventIndexedWriteFn)(u16, s16, u16);

/* Dispatch entries use the original accessors, including narrow results and values. */
u8 squad_get_member_index(s32 squad, s32 slot);
unsigned short character_get_player_hp(int index);
unsigned char character_get_player_primary_class_id(int index);
unsigned char character_get_player_secondary_class_id(int index);
unsigned char character_get_player_status_flags(int index);
unsigned char character_get_player_gender(int index);
unsigned short character_get_scenario_hp(int index);
unsigned char character_get_scenario_primary_class_id(int index);
unsigned char character_get_scenario_secondary_class_id(int index);
unsigned char character_get_scenario_status_flags(int index);
unsigned char character_get_scenario_gender(int index);
s32 event_flag_test_word_argument(s32 flag);
unsigned char squad_get_flags(int squad);
unsigned short army_get_player_soldier_hp(int index);
unsigned char army_get_player_soldier_status_flags(int index);
unsigned short army_get_scenario_soldier_hp(int index);
unsigned char army_get_scenario_soldier_status_flags(int index);
unsigned char dialogue_get_result_byte(int index);
int stage_site_get_flag_0x02(int index);
int stage_site_get_flag_0x04(int index);
int stage_site_has_neither_control_flag(int index);
u8 world_map_read_path_flag_byte(s32 value);
unsigned char func_00046314(int index);
unsigned char func_00046324(int index);
int func_00046334(void);
int stage_flag_read_indexed(int index, int unused);
unsigned char character_get_player_alignment(int index);
void squad_set_member_index(s32 squad, s32 slot, u8 value);
void event_flag_set_indexed(s32 flag, s32 unused, s32 value);
void squad_set_flags(int squad, int unused, signed char value);
void stage_site_set_flag_0x02(int unused0, int unused1, int index);
void stage_site_set_flag_0x04(int unused0, int unused1, int index);
void stage_site_clear_control_flags(int unused0, int unused1, int index);
void world_map_write_node_kind_indexed(s32 a, s32 unused, s32 b);
void world_map_write_path_flag_indexed(s32 a, s32 unused, s32 b);
void func_0004649c(int index, int unused, signed char value);
void func_000464ac(int index, int unused, signed char value);
void cutscene_set_translation_entry(int index, int unused, signed short value);

void stage_flag_write_indexed(s32 flag, s32 unused, s32 value);
u16 inventory_lookup_item_slot_u16(s32 a);
unsigned char inventory_get_item_total_count_at_index(int index);
unsigned short inventory_get_item_id_at_index(int index);
unsigned char inventory_get_item_equipped_count_at_index(int index);
u16 inventory_lookup_equipment_slot_u16(s32 a);
unsigned char inventory_get_equipment_total_count_at_index(int index);
unsigned short inventory_get_equipment_id_at_index(int index);
unsigned char inventory_get_equipment_equipped_count_at_index(int index);
unsigned char character_get_player_element(int index);
void story_event_probe_rom_mask(int mask, int unused, int value);
void inventory_set_item_total_count_at_index(int index, int unused, signed char value);
void inventory_set_item_id_at_index(int index, int unused, signed short value);
void inventory_set_item_equipped_count_at_index(int index, int unused, signed char value);
void inventory_set_equipment_total_count_at_index(int index, int unused, signed char value);
void inventory_set_equipment_id_at_index(int index, int unused, signed short value);
void inventory_set_equipment_equipped_count_at_index(int index, int unused, signed char value);
void character_delete_record_indexed(s32 a, s32 unused, s32 b);
void world_map_write_node_marker_indexed(s32 a, s32 unused, s32 b);

u16 D_8018F1A0 = 0;
u16 D_8018F1A2 = 0;
void *D_8018F1A4 = 0;
static u32 sRequestPadding[2] = { 0 };

/* The final read (selectors 0xE0 through 0xE4) occupies the write base.
 * Writes below 8 stall. The next group starts with a null callback at
 * write index 28. Keep these overlapping indices in one array. */
typedef union {
    EventReadFn read;
    EventWriteFn write;
} EventCallback;

enum { EVENT_WRITE_BASE = 28, EVENT_INVENTORY_READ_BASE = 56 };

static EventCallback sEventCallbacks[] = {
    { .read = 0 },
    { .read = (EventReadFn)squad_get_member_index },
    { .read = (EventReadFn)character_get_player_hp },
    { .read = (EventReadFn)character_get_player_primary_class_id },
    { .read = (EventReadFn)character_get_player_secondary_class_id },
    { .read = (EventReadFn)character_get_player_status_flags },
    { .read = (EventReadFn)character_get_player_gender },
    { .read = (EventReadFn)character_get_scenario_hp },
    { .read = (EventReadFn)character_get_scenario_primary_class_id },
    { .read = (EventReadFn)character_get_scenario_secondary_class_id },
    { .read = (EventReadFn)character_get_scenario_status_flags },
    { .read = (EventReadFn)character_get_scenario_gender },
    { .read = (EventReadFn)event_flag_test_word_argument },
    { .read = (EventReadFn)squad_get_flags },
    { .read = (EventReadFn)army_get_player_soldier_hp },
    { .read = (EventReadFn)army_get_player_soldier_status_flags },
    { .read = (EventReadFn)army_get_scenario_soldier_hp },
    { .read = (EventReadFn)army_get_scenario_soldier_status_flags },
    { .read = (EventReadFn)dialogue_get_result_byte },
    { .read = (EventReadFn)stage_site_get_flag_0x02 },
    { .read = (EventReadFn)stage_site_get_flag_0x04 },
    { .read = (EventReadFn)stage_site_has_neither_control_flag },
    { .read = 0 },
    { .read = (EventReadFn)world_map_read_path_flag_byte },
    { .read = (EventReadFn)func_00046314 },
    { .read = (EventReadFn)func_00046324 },
    { .read = (EventReadFn)func_00046334 },
    { .read = stage_flag_read_indexed },
    { .read = (EventReadFn)character_get_player_alignment },

    /* Write selectors start at index one. */
    { .write = (EventWriteFn)squad_set_member_index },
    { .write = 0 },
    { .write = 0 },
    { .write = 0 },
    { .write = 0 },
    { .write = 0 },
    { .write = 0 },
    { .write = 0 },
    { .write = 0 },
    { .write = 0 },
    { .write = 0 },
    { .write = event_flag_set_indexed },
    { .write = (EventWriteFn)squad_set_flags },
    { .write = 0 },
    { .write = 0 },
    { .write = 0 },
    { .write = 0 },
    { .write = 0 },
    { .write = stage_site_set_flag_0x02 },
    { .write = stage_site_set_flag_0x04 },
    { .write = stage_site_clear_control_flags },
    { .write = world_map_write_node_kind_indexed },
    { .write = world_map_write_path_flag_indexed },
    { .write = (EventWriteFn)func_0004649c },
    { .write = (EventWriteFn)func_000464ac },
    { .write = (EventWriteFn)cutscene_set_translation_entry },
    { .write = stage_flag_write_indexed },

    /* Inventory reads. */
    { .read = 0 },
    { .read = (EventReadFn)inventory_lookup_item_slot_u16 },
    { .read = (EventReadFn)inventory_get_item_total_count_at_index },
    { .read = (EventReadFn)inventory_get_item_id_at_index },
    { .read = (EventReadFn)inventory_get_item_equipped_count_at_index },
    { .read = (EventReadFn)inventory_lookup_equipment_slot_u16 },
    { .read = (EventReadFn)inventory_get_equipment_total_count_at_index },
    { .read = (EventReadFn)inventory_get_equipment_id_at_index },
    { .read = (EventReadFn)inventory_get_equipment_equipped_count_at_index },
    { .read = 0 },
    { .read = 0 },
    { .read = (EventReadFn)character_get_player_element },
};

static EventWriteFn D_8018F2C0[12] = {
    story_event_probe_rom_mask,
    0,
    (EventWriteFn)inventory_set_item_total_count_at_index,
    (EventWriteFn)inventory_set_item_id_at_index,
    (EventWriteFn)inventory_set_item_equipped_count_at_index,
    0,
    (EventWriteFn)inventory_set_equipment_total_count_at_index,
    (EventWriteFn)inventory_set_equipment_id_at_index,
    (EventWriteFn)inventory_set_equipment_equipped_count_at_index,
    character_delete_record_indexed,
    world_map_write_node_marker_indexed,
    0,
};

static s32 sEventReserved = 0;
static s32 D_8018F2F4 = 0;
static s16 D_8018F2F8[] = { 1, 2, 4, 8, 16, 32 };
static s32 D_8018F304[] = { 0x1000, 0x2000, 0x4000, 0x8000 };
static u32 sEventMaskPadding[3] = { 0 };

struct EventInstruction {
    s8 opcode;
    s8 operand;
};

/* The interpreter's eight opcode words follow the saved cursors in this frame. */
struct EventFrame {
    u16 savedCursor[32];
    u16 words[8];
    struct EventInstruction instruction;
};

union EndMarker {
    struct {
        unsigned int padding : 16;
        unsigned int value : 16;
    } bits;
    u32 whole;
};

typedef struct {
    u8 row, index, field02, phase;
    u16 cursor;
    s16 field06;
    s16 field08;
    u8 pad_0A[2];
    s32 request;
    s32 field10;
    s32 result;
    u8 pad_18[8];
    u32 data20[0x10];
    u16 field60;
    u16 field62;
} EventContext;

typedef struct {
    u16 year;
    u8 month;
    u8 day;
} EventDate;

extern EventContext D_80197B00;
extern u8 D_80197B01;
extern s16 D_80197B08;
extern u16 D_80197B60;
extern u8 D_80197B62;
extern u8 D_8018F481;
extern u8 D_801936A7;
extern u8 g_chaos_frame;
extern u8 D_801936AE;
extern u8 D_801936B0[];
extern u8 D_801939D1;
extern u8 D_801939D7;
extern u8 *D_80193A8C;
extern u16 D_80196A2C_hours;
extern u8 g_stage_clock_minute;
extern u8 D_80196A2F;
extern EventDate g_calendar_date;
extern EventDate D_80196A72;
extern u8 D_80196A74;
extern u8 D_80196A75;
extern u8 D_80196A9A; /* World map selector */
extern u16 D_80196A9C[4];
extern u16 D_80196A9E;
extern u8 D_80196AEA;
extern u8 D_80196AEB;
extern u8 D_8022A999;
extern TimeStamp D_8023DF10;
extern u16 D_80193678;
extern u8 D_8019367A;
extern u8 D_8019367B;

extern s32 D_80190F10;
extern u8 D_0275DD2C[];
extern u8 D_8018FAE0;
extern u8 D_8018FBDC;
extern s32 D_80197B14;
extern u8 D_801936AA;
extern u8 D_80196AE9;
extern u8 D_80197B20[];
extern u32 g_player_goth;
extern TimeStamp D_80197810[];
extern volatile u8 D_80197B03;
extern volatile s32 D_80197B0C;
extern s32 D_80197B10;
extern void *volatile D_80197B18;
extern void *volatile D_80197B1C;
extern u16 D_80197B04;
extern u8 D_801936A8;

void func_0005c090(s32 flag, s32 value);
s32 inventory_find_item_index(s32 a);
void character_delete_record(u8 a, u8 b);
void world_map_set_node_marker(u8 a, u8 b);
void func_0002de50(u32 rom_address, u8 *destination, u32 bytes);
s32 rand(void);
void *memmove_0002cc00(void *destination, const void *source, unsigned int count);
void event_flag_set(s32, s32);
u8 func_0004890C(u8);
void army_remove_class_or_queue_roster_request(s32 mode, s32 kind, s32 value, u8 extra);
void character_promote_matching_class(u8, u8, u8);
void legion_init_first_event_record(void);
void calendar_shift_days_with_story_events(s16);
s32 story_event_read_scene_trailer_code(s32);
void func_000493d4(u16 *, u16 *, u8);
void cutscene_panel_set_line_visibility(s32 unused, s32 index, u8 set);
void cutscene_panel_set_subject_text_variant(u8, u8);
void cutscene_panel_set_grid_scene_id(u8);
s32 story_event_resume_dispatch(void);
void story_event_reload_programs(void);
void *resource_free(void *resource);
s32 func_0004813C(s32 request);

s32 story_event_read_masked_rom_word(s32 mask);

/* === Stage flags and inventory reads === */

/*
 * Write stage bit flag in D_80197168. Any nonzero value sets it and zero clears it.
 * The middle argument is ignored.
 */
void stage_flag_write_indexed(s32 flag, s32 unused, s32 value)
{
    func_0005c090(flag, value);
}

/*
 * The item and equipment tables both use four byte rows. ID occupies +0, assigned
 * count +2 and total count +3. Direct accessors expect valid slots.
 */

/*
 * Look up the low halfword of a among 40 item IDs. Return the first slot or 0x1FF on
 * a miss.
 */
u16 inventory_lookup_item_slot_u16(s32 a)
{
    return inventory_find_item_index((u16)a);
}

/* Return the full item count in slot index, including assigned items. */
unsigned char inventory_get_item_total_count_at_index(int index)
{
    return g_item_inventory[index].field03;
}

/* Return the halfword item ID in slot index. */
unsigned short inventory_get_item_id_at_index(int index)
{
    return g_item_inventory[index].field00;
}

/* Return the assigned item count in slot index. */
unsigned char inventory_get_item_equipped_count_at_index(int index)
{
    return g_item_inventory[index].field02;
}

/*
 * Look up the low halfword of a among 0x116 equipment IDs. Return the first slot or
 * 0x1FF on a miss.
 */
u16 inventory_lookup_equipment_slot_u16(s32 a)
{
    return inventory_find_equipment_index((u16)a);
}

/* Return the total count in equipment slot index, including equipped copies. */
unsigned char inventory_get_equipment_total_count_at_index(int index)
{
    return g_equipment_inventory[index].total_count;
}

/* Return the halfword equipment ID in slot index. */
unsigned short inventory_get_equipment_id_at_index(int index)
{
    return g_equipment_inventory[index].equipment_id;
}

/* Return the equipped count in equipment slot index. */
unsigned char inventory_get_equipment_equipped_count_at_index(int index)
{
    return g_equipment_inventory[index].equipped_count;
}

/* Return the element byte of player character index. */
unsigned char character_get_player_element(int index)
{
    return g_player_character_records[index].record.element;
}

/*
 * Probe mask and discard the result. This can populate the shared ROM cache. The
 * other two arguments are ignored.
 */
void story_event_probe_rom_mask(int mask, int unused, int value)
{
    story_event_read_masked_rom_word(mask);
}

/* === Direct inventory and roster writes === */

/*
 * Store value as the total byte of item slot index. These six writers ignore argument
 * two and perform no bounds check, stack cap or recount.
 */
void inventory_set_item_total_count_at_index(int index, int unused, signed char value)
{
    g_item_inventory[index].field03 = value;
}

/* Replace the halfword ID of item slot index without changing either count. */
void inventory_set_item_id_at_index(int index, int unused, signed short value)
{
    g_item_inventory[index].field00 = value;
}

/* Replace the assigned byte in item slot index independently of its total. */
void inventory_set_item_equipped_count_at_index(int index, int unused, signed char value)
{
    g_item_inventory[index].field02 = value;
}

/* Write the low byte of value as the equipment total at index. */
void inventory_set_equipment_total_count_at_index(int index, int unused, signed char value)
{
    g_equipment_inventory[index].total_count = value;
}

/* Replace the equipment ID at index with the halfword bit pattern of value. */
void inventory_set_equipment_id_at_index(int index, int unused, signed short value)
{
    g_equipment_inventory[index].equipment_id = value;
}

/* Write the equipped byte at index even if it exceeds the stored total. */
void inventory_set_equipment_equipped_count_at_index(int index, int unused, signed char value)
{
    g_equipment_inventory[index].equipped_count = value;
}

/*
 * Delete row a in roster b, using the low byte of each. Roster zero also updates
 * player stock and roster order. Other values select the scenario table.
 */
void character_delete_record_indexed(s32 a, s32 unused, s32 b)
{
    character_delete_record(b, a);
}

/*
 * Use a as a one based node number and b as its marker, both narrowed to bytes. Use 0
 * or 1 for b to fit the bit field.
 */
void world_map_write_node_marker_indexed(s32 a, s32 unused, s32 b)
{
    world_map_set_node_marker(a, b);
}

/* === Cached data and scene requests === */

/*
 * Return the bits selected by the low byte of mask. This is a mask, so more than one
 * bit may be returned.
 */
s32 story_event_read_masked_rom_word(s32 mask)
{
    if (!D_8018F2F4) {
        /* Fetch the four byte word only while the cache flag is clear. */
        func_0002de50((u32)D_0275DD2C, (u8 *)&D_80190F10, 4);
        D_8018F2F4 = 1;
    }
    return (u8)mask & D_80190F10;
}

/* Release the primary and secondary programs and null both context pointers. */
void story_event_free_programs(void)
{
    void *volatile *p = &D_80197B18;
    resource_free(*p);
    resource_free(D_80197B1C);
    *p = 0;
    D_80197B1C = 0;
}

/*
 * Map the low byte of operand to a request halfword. Unlisted values return 0xFFFE.
 * Some requests also select a variant through separate global bytes.
 */
u16 story_event_map_scene_request(s32 operand)
{
    u16 request = 0xFFFE;

    switch ((u8)operand) {
    case 1:
        request = 0x8002;
        break;
    case 2:
        request = 0x8003;
        break;
    case 3:
        request = 0x8005;
        break;
    case 4:
        D_801939D1 = 1;
        request = 0x8007;
        break;
    /* Operands 11 through 14 give the codes from 1 through 4 with bit 0x8000 clear. */
    case 11:
        request = 2;
        break;
    case 12:
        request = 3;
        break;
    case 13:
        request = 5;
        break;
    case 14:
        D_801939D1 = 1;
        request = 7;
        break;
    case 18:
        request = 0x13;
        break;
    case 19:
        request = 0x11;
        break;
    /*
     * Operands 4, 20 and 21 all request 0x8007 with D_801939D1 equal to 1, 2 and 0
     * respectively.
     */
    case 20:
        D_801939D1 = 2;
        request = 0x8007;
        break;
    case 21:
        D_801939D1 = 0;
        request = 0x8007;
        break;
    /*
     * For request 0x8016 only operands 23 through 25 also set D_8018FBDC. Operands 22
     * and 27 leave its old value intact.
     */
    case 22:
        D_8018FAE0 = 1;
        request = 0x8016;
        break;
    case 23:
        D_8018FAE0 = 0;
        D_8018FBDC = 0;
        request = 0x8016;
        break;
    case 24:
        request = 0x8016;
        D_8018FAE0 = 0;
        D_8018FBDC = 1;
        break;
    case 25:
        request = 0x8016;
        D_8018FAE0 = 0;
        D_8018FBDC = 2;
        break;
    case 26:
        request = 0xFFFD;
        break;
    case 27:
        D_8018FAE0 = 3;
        request = 0x8016;
        break;
    /* Keep the unused in-range operands on their own switch target. */
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
    case 10:
    case 15:
    case 16:
    case 17:
        request = 0xFFFE;
        break;
    }
    return request;
}

/* === Story instruction execution === */

/*
 * Execute from program at the current instruction cursor. Return 0 to finish a step,
 * 1 for a request or 2 to reselect the script in the group runner. These returns
 * bypass the ordinary cursor advance.
 *
 * The comments below use w0 through w7 for frame.words. A combined operand uses the
 * instruction operand as its high byte and the low byte of the indicated word.
 * Relative offsets count instructions from the next instruction.
 */
s32 story_event_run_program(s32 program)
{
    struct EventFrame frame;
    struct EventFrame *registers;
    volatile u16 *programCursor;
    volatile u8 *requestPending;
    u16 *sceneRequest;
    u32 emptyRecordId;
    EventReadFn readCallback;
    u16 requestCode;
    s16 sceneFlags;
    s32 readArgument;
    s32 readIndexOrSelector;
    s32 immediateWordIndex;
    s32 readSelectorKind;
    s32 writeSelectorKind;
    s32 arithmeticWordIndex;
    s32 arithmeticImmediate;
    s32 arithmeticSourceIndex;
    s32 writeWordIndex;
    s32 recordIndex;
    s32 sceneStatus;
    s32 requestOperand;
    s32 rangeIndex;
    s32 readWordIndex;
    u16 stackDepth;
    u16 *quotientDestination;
    u16 *remainderDestination;
    u16 *readObjectWord;
    u16 *writeObjectWord;
    u32 immediateOperation;
    u32 readSelector;
    s16 callbackSelector;
    u32 arithmeticOperation;
    u8 *nextEventByte;
    TimeStamp *recordSlot;

    /*
     * Only stack depth is initialized. Scripts must supply word values before use and
     * keep pushes and pops within the shared 32 halfwords.
     */
    stackDepth = 0;
    registers = &frame;
    /* KMC allocates the cursor and depth before merging the advance paths.
     * Keep the explicit advances in the five handlers that use continue. */
    for (;;) {
        sceneRequest = &D_8018F1A0;
        programCursor = &D_80197B04;
        /*
         * Pending is context byte +2. The cursor at +4 is read as signed for this
         * fetch.
         */
        requestPending = (volatile u8 *)programCursor - 2;
        emptyRecordId = 0xFF;
        frame.instruction = ((struct EventInstruction *)program)[(s16)D_80197B04];
        switch ((u8) ((volatile struct EventInstruction *)&frame.instruction)->opcode) {
        /*
         * 0x03 saves the current cursor and takes the 0x02 jump. The combined
         * displacement uses w0. Both paths advance once before fetching again.
         */
        case 0x3:
            registers->savedCursor[stackDepth++] = *programCursor;
            /* fallthrough */
        case 0x2:
            *programCursor = (s16) ((u16)*programCursor + ((u8)frame.words[0] + ((u8)frame.instruction.operand << 8)));
            *programCursor = (u16)(*programCursor + 1);
            continue;
        /* Popping a saved cursor resumes after the instruction that pushed it. */
        case 0x4:
            D_80197B04 = registers->savedCursor[--stackDepth];
            break;
        /* 0x05 and 0x06 push and pop a selected word on that same stack. */
        case 0x5:
            registers->savedCursor[stackDepth++] = registers->words[(u8)frame.instruction.operand & 7];
            break;
        case 0x6: {
            u8 operand = (u8)frame.instruction.operand;
            registers->words[operand & 7] = registers->savedCursor[--stackDepth];
            break;
        }
        /*
         * 0x10 requests scene w0 and marks it pending. The group row selects a signed
         * mask that seeds the result at context offset +0x14.
         */
        case 0x10: {
            u16 scene = frame.words[0];
            sceneRequest[1] = 0x8002;
            *requestPending = 1;
            sceneRequest[0] = scene;
            sceneFlags = D_8018F2F8[((u8 *)requestPending)[-2]];
            *(s32 *)(requestPending + 0x12) = (s32) sceneFlags;
            /*
             * Only mask 0x10 sets scene bit 0x4000 here. Trailer codes 2 and 7
             * suppress result bit 0x800. Operand bit 0x80 adds result bit 0x400.
             */
            if (sceneFlags == 0x10) {
                sceneRequest[0] = scene | 0x4000;
                sceneStatus = story_event_read_scene_trailer_code(scene);
                if (sceneStatus != 2) {
                    if (sceneStatus != 7) {
                        *(s32 *)(requestPending + 0x12) |= 0x800;
                    }
                }
                if ((u8)frame.instruction.operand & 0x80) {
                    s32 *flags = &D_80197B14;
                    *flags |= 0x400;
                }
            }
            {
                s32 *flags = &D_80197B14;
                /*
                 * All groups add one of four result masks selected by operand bits 0
                 * and 1.
                 */
                *flags |= D_8018F304[(u8)frame.instruction.operand & 3];
            }
            /* Operand bit 0x40 clears the scene bit last, even if just set above. */
            if ((u8)frame.instruction.operand & 0x40) {
                sceneRequest[0] = (u16) (sceneRequest[0] & 0xBFFF);
            }
            return 1;
        }
        /*
         * 0x11 compares the full combined operand to 1. On equality, set step to 0xFF
         * so the next byte increment wraps to step zero. Direct 0x2F skips that
         * store.
         */
        case 0x11:
            requestOperand = (u8)frame.words[0] + ((u8)frame.instruction.operand << 8);
            if (requestOperand == 1) {
                D_80197B01 = emptyRecordId;
            case 0x2F:
                return 0;
            }
            /*
             * Otherwise map only the low byte and return without marking a request
             * pending.
             */
            sceneRequest[0] = 0U;
            sceneRequest[1] = story_event_map_scene_request(requestOperand & 0xFF);
            D_80197B14 = 0;
            return 1;
        /*
         * 0x12 clears event flags from the low byte of w0 up to but excluding its
         * high byte. Store the new selector and return without stepping the cursor.
         */
        case 0x12: {
            u16 range = frame.words[0];
            rangeIndex = range & 0xFF;
            while (rangeIndex < (s32)(range >> 8)) {
                event_flag_set(rangeIndex, 0);
                range = frame.words[0];
                rangeIndex++;
            }
            D_801936A8 = (u8)frame.instruction.operand;
            return 2;
        }
        /*
         * 0x13 maps the operand directly. Even the fallback code 0xFFFE passes the
         * pending test.
         */
        case 0x13:
            requestCode = story_event_map_scene_request((u8)frame.instruction.operand);
            D_8018F1A2 = requestCode;
            if (requestCode & 0xFFFF) {
                *requestPending = 1;
                *(s32 *)(requestPending + 0x12) = 0;
                return 1;
            }
            break;
        /*
         * 0x15 inserts a dated event. Search all 121 IDs for a duplicate before
         * looking for the insertion position. ID 0xFF is also the free slot marker.
         */
        case 0x15: {
            s16 index = 0;
            u8 id = (u8)frame.instruction.operand;
            u8 found;
            s32 value;

        scan_records:
            found = D_80197810[index].unk00[0];
            if (found != id) {
                index++;
                if (index < 121) {
                    goto scan_records;
                }
            }
            if (index < 121) {
                break;
            }

            index = 0;
            /*
             * Compare 600 * w0 + 40 * w1 + w2 before narrowing month and day for
             * storage. These are ordering weights, independent of actual month
             * lengths.
             */
            value = frame.words[2] + frame.words[1] * 40 + frame.words[0] * 600;
            do {
                recordIndex = index;
                recordSlot = &D_80197810[recordIndex];
                if (recordSlot->unk00[0] == emptyRecordId) {
                    goto insert_record;
                }
                /*
                 * Equal keys stay ahead of the new row. A full table with no larger
                 * key is unchanged.
                 */
                if (value < recordSlot->lo + recordSlot->mid * 40 + recordSlot->hi * 600) {
                    goto shift_records;
                }
                index++;
            } while (index < 121);
            break;
        }
        /*
         * 0x16 removes a class or queues a roster request. For exact operands 5
         * through 8, let j = operand minus 5. The request index is 0x1AE + j + 4 *
         * func_0004890C(j).
         */
        case 0x16: {
            u8 operand = (u8)frame.instruction.operand;
            u32 argument = operand & 0xFF;
            if (argument == 5) {
                army_remove_class_or_queue_roster_request(0, 0, ((u8)func_0004890C(0) * 4) + 0x1AE, 1);
            } else if (argument == 6) {
                army_remove_class_or_queue_roster_request(0, 0, ((u8)func_0004890C(1) * 4) + 0x1AF, 1);
            } else if (argument == 7) {
                army_remove_class_or_queue_roster_request(0, 0, ((u8)func_0004890C(2) * 4) + 0x1B0, 1);
            } else if (argument == 8) {
                army_remove_class_or_queue_roster_request(0, 0, ((u8)func_0004890C(3) * 4) + 0x1B1, 1);
            } else {
                /*
                 * Bit 7 selects removal, bit 6 supplies the option, and bits 0
                 * through 5 supply kind. w0 carries the class or request value.
                 */
                army_remove_class_or_queue_roster_request(argument >> 7, operand & 0x3F, frame.words[0], (argument >> 6) & 1);
            }
            break;
        }
        case 0x17:
            /*
             * Interpret the combined w0 operand as signed days. Even zero runs the
             * daily entry once.
             */
            calendar_shift_days_with_story_events((s16) ((u8)frame.words[0] + ((u8)frame.instruction.operand << 8)));
            *programCursor = (u16)(*programCursor + 1);
            continue;
        case 0x18:
            D_801939D7 = (u8)frame.instruction.operand;
            break;
        case 0x19:
            /* Save a node number and its replacement byte for 0x29. */
            D_80196AEA = (u8)frame.instruction.operand;
            D_80196AEB = (u8)frame.words[0];
            break;
        case 0x1A:
            /* Map coordinates use all of w0 for x and the unsigned operand for y. */
            D_80196A9C[0] = frame.words[0];
            D_80196A9E = (u8)frame.instruction.operand;
            break;
        case 0x1B:
            /*
             * Append one byte at w7, then use the incremented index next time. The
             * 0x40 byte context buffer has no bounds check here.
             */
            D_80193A8C = D_80197B20;
            nextEventByte = D_80197B20 + frame.words[7];
            frame.words[7] += 1;
            *nextEventByte = (u8)frame.instruction.operand;
            break;
        case 0x1C:
        case 0x1D:
            /*
             * 0x1C sets and 0x1D clears a bit in D_8023E5FF. The helper ignores w0,
             * subtracts 1 from the combined w1 operand and uses the low byte as the
             * bit index.
             */
            cutscene_panel_set_line_visibility((u8)frame.words[0], (s16) ((u8)frame.words[1] + ((u8)frame.instruction.operand << 8)), (u8)frame.instruction.opcode == 0x1C);
            break;
        case 0x1E:
            /*
             * Find the low byte of w0 in D_8023DF18 before its 0xFF terminator. Store
             * the operand at the first matching index in D_8023E5D0.
             */
            cutscene_panel_set_subject_text_variant((u8)frame.words[0], (u8)frame.instruction.operand);
            *programCursor = (u16)(*programCursor + 1);
            continue;
        case 0x1F:
            /* Store the operand byte at D_8023DF0C. */
            cutscene_panel_set_grid_scene_id((u8)frame.instruction.operand);
            *programCursor = (u16)(*programCursor + 1);
            continue;
        case 0x20:
            legion_init_first_event_record();
            *programCursor = (u16)(*programCursor + 1);
            continue;
        case 0x21:
            if ((D_80196AE9 = (u8)frame.instruction.operand) == 0) {
                /* A zero operand also clears all ten 11 byte LegionRecord rows. */
                bzero(g_legion_records, 0x6E);
            }
            break;
        case 0x22:
            /*
             * Match the operand against primary classes. w0 packs the new primary
             * above the new secondary.
             */
            character_promote_matching_class((u8)frame.instruction.operand, frame.words[0] & 0xFF, frame.words[0] >> 8);
            break;
        case 0x28:
            /* Use the low byte of w5 to look up group and offset in w6 and w7. */
            func_000493d4(&frame.words[6], &frame.words[7], (u8)frame.words[5]);
            break;
        case 0x29: {
            u8 *target = &D_801936AA;
            /*
             * Compare the low six selector bits with the node from 0x19. A match
             * substitutes its replacement byte. World map script selection uses seven
             * bits.
             */
            u32 masked = D_80196A9A & 0x3F;
            u8 value = masked;
            if (D_80196AEA == masked) {
                value = D_80196AEB;
                *target = value;
            } else {
                *target = value;
            }
            break;
        }
        case 0x2D:
            /*
             * Branch on an unsigned goth balance below w0. This instruction spends
             * nothing.
             */
            if (g_player_goth < frame.words[0]) {
                *programCursor = (u16)(*programCursor + (s8)frame.instruction.operand);
            }
            break;
        case 0x2E: {
            u32 *value = &g_player_goth;
            /*
             * Subtract a signed amount from the unsigned balance, with no clamp.
             * 0xFFFF adds one. Subtracting one at zero wraps to 0xFFFFFFFF.
             */
            s16 decrement = ((u8)frame.instruction.operand << 8) + (u8)frame.words[0];
            *value -= decrement;
            break;
        }
        /*
         * 0x60 through 0x67 read into the word selected by the low three opcode bits.
         * The operand selects a source.
         */
        case 0x60:
        case 0x61:
        case 0x62:
        case 0x63:
        case 0x64:
        case 0x65:
        case 0x66:
        case 0x67: {
            u16 *words;
            u8 opcode = ((volatile struct EventInstruction *)&frame.instruction)->opcode;
            u8 operand = (u8)frame.instruction.operand;
            readWordIndex = opcode & 7;
            readSelector = operand & 0xFF;
            /*
             * Special reads start at 0xE5. The 0xE4 case inside this switch is
             * unreachable. A read of 0xE4 uses the callback table below.
             */
            if (readSelector >= 0xE5U) {
                switch (readSelector) {
                case 0xE4:
                    registers->words[readWordIndex] = (u16) D_80197B62;
                    break;
                case 0xE5:
                    registers->words[readWordIndex] = (u16) D_8022A999;
                    break;
                case 0xE6:
                    registers->words[readWordIndex] = D_80197B60;
                    break;
                case 0xE7:
                    registers->words[readWordIndex] = (u16) D_8018F481;
                    break;
                case 0xE8:
                    registers->words[readWordIndex] = (u16) D_801936A8;
                    break;
                case 0xE9:
                    registers->words[readWordIndex] = (u16) D_801936A7;
                    break;
                case 0xEA:
                    /* Store only the low 16 bits of the random result. */
                    registers->words[readWordIndex] = rand();
                    break;
                case 0xEB:
                    registers->words[readWordIndex] = (u16) D_8023DF10.unk00[0];
                    break;
                case 0xEC:
                    registers->words[readWordIndex] = *(u16 *)D_801936B0;
                    break;
                case 0xED:
                    registers->words[readWordIndex] = (u16) D_801936AE;
                    break;
                /*
                 * 0xEE through 0xF0 read the separate year, month and day initialized
                 * at D_80193678.
                 */
                case 0xEE:
                    registers->words[readWordIndex] = D_80193678;
                    break;
                case 0xEF:
                    registers->words[readWordIndex] = (u16) D_8019367A;
                    break;
                case 0xF0:
                    registers->words[readWordIndex] = (u16) D_8019367B;
                    break;
                case 0xF1:
                    registers->words[readWordIndex] = D_80196A72.year;
                    break;
                case 0xF2:
                    registers->words[readWordIndex] = (u16) D_80196A74;
                    break;
                case 0xF3:
                    registers->words[readWordIndex] = (u16) D_80196A75;
                    break;
                /*
                 * 0xF4 through 0xF6 read the current campaign date. There is no 0xF7
                 * assignment.
                 */
                case 0xF4:
                    registers->words[readWordIndex] = g_calendar_date.year;
                    break;
                case 0xF5:
                    registers->words[readWordIndex] = (u16) g_calendar_date.month;
                    break;
                case 0xF6:
                    registers->words[readWordIndex] = (u16) g_calendar_date.day;
                    break;
                case 0xF8:
                    /*
                     * Unlike 0xFD, add one to the second battle side's squad index.
                     * The destination word can hold 256.
                     */
                    registers->words[readWordIndex] = (s16) (g_battle_side1_source.squad_index + 1);
                    break;
                case 0xF9:
                    registers->words[readWordIndex] = (u16) D_80196A9A;
                    break;
                case 0xFA:
                    registers->words[readWordIndex] = (u16)D_80197B08;
                    break;
                /*
                 * BattleClashDescriptor starts with flags and terrain. The next two
                 * selectors read squad indices for side 1 at +0x10 and side 0 at +4.
                 */
                case 0xFB:
                    registers->words[readWordIndex] = (u16) g_battle_clash_descriptor.flags;
                    break;
                case 0xFC:
                    registers->words[readWordIndex] = (u16) g_battle_clash_descriptor.terrain;
                    break;
                case 0xFD:
                    registers->words[readWordIndex] = (u16) g_battle_side1_source.squad_index;
                    break;
                case 0xFE:
                    registers->words[readWordIndex] = (u16) g_battle_side0_source.squad_index;
                    break;
                case 0xFF:
                    /* Read the current chaos frame byte. */
                    registers->words[readWordIndex] = (u16) g_chaos_frame;
                    break;
                default:
                    break;
                }
                break;
            }
            words = frame.words;
            /*
             * Operand bits 0 through 2 choose a word. The upper five bits select the
             * operation.
             */
            readObjectWord = &words[operand & 7];
            readSelectorKind = operand & 0xF8;
            switch (readSelectorKind) {
            case 0:
                /*
                 * Selectors 0 through 7 copy just the low byte, clearing the high
                 * byte.
                 */
                registers->words[readWordIndex] = (u16) (u8)*readObjectWord;
                goto next_instruction;
            case 8:
                /*
                 * Selectors 8 through 15 pass w7 first and the signed selected word
                 * second.
                 */
                readArgument = frame.words[7];
                readIndexOrSelector = (s16) *readObjectWord;
                readCallback = sEventCallbacks[1].read;
                break;
            default:
                /*
                 * All remaining ordinary reads pass the signed word first and zero
                 * second.
                 */
                readArgument = (s16) *readObjectWord;
                readCallback = sEventCallbacks[(u8)frame.instruction.operand >> 3].read;
                readIndexOrSelector = 0;
                break;
            }
            goto invoke_read_callback;
        }
        /*
         * 0x68 through 0x6F load an unsigned byte into a full word. Pair with 0x88
         * through 0x8F to build a 16 bit constant.
         */
        case 0x68:
        case 0x69:
        case 0x6A:
        case 0x6B:
        case 0x6C:
        case 0x6D:
        case 0x6E:
        case 0x6F: {
            u16 result = (u8)frame.instruction.operand;
            registers->words[(u8)frame.instruction.opcode & 7] = result;
            break;
        }
        /*
         * 0x70 through 0x77 write the selected word. Unlike reads, special writes
         * include selector 0xE4.
         */
        case 0x70:
        case 0x71:
        case 0x72:
        case 0x73:
        case 0x74:
        case 0x75:
        case 0x76:
        case 0x77: {
            u32 selector;
            u16 *words;
            u8 opcode = ((volatile struct EventInstruction *)&frame.instruction)->opcode;
            selector = (u8)((volatile struct EventInstruction *)&frame.instruction)->operand;
            writeWordIndex = opcode & 7;
            /* Keep both byte conversions so KMC places the base setup in the
             * taken delay slot and still reloads the packed operand below. */
            if ((u8)selector >= 0xE4U) {
                switch ((u8)selector) {
                case 0xE4:
                    D_80197B62 = (u8) registers->words[writeWordIndex];
                    break;
                case 0xE5:
                    D_8022A999 = (u8) registers->words[writeWordIndex];
                    break;
                case 0xE6:
                    D_80197B60 = (u16) registers->words[writeWordIndex];
                    break;
                case 0xE7:
                    D_8018F481 = (u8) registers->words[writeWordIndex];
                    break;
                case 0xE8:
                    D_801936A8 = (u8) registers->words[writeWordIndex];
                    break;
                case 0xE9:
                    D_801936A7 = (u8) registers->words[writeWordIndex];
                    break;
                case 0xEB:
                    D_8023DF10.unk00[0] = (u8) registers->words[writeWordIndex];
                    break;
                case 0xEC:
                    *(u16 *)D_801936B0 = (u16) registers->words[writeWordIndex];
                    break;
                case 0xED:
                    D_801936AE = (u8) registers->words[writeWordIndex];
                    break;
                case 0xEE:
                    /*
                     * The date at D_80193678 is writable here. Writing the current
                     * date selectors below would loop forever.
                     */
                    D_80193678 = (u16) registers->words[writeWordIndex];
                    break;
                case 0xEF:
                    D_8019367A = (u8) registers->words[writeWordIndex];
                    break;
                case 0xF0:
                    D_8019367B = (u8) registers->words[writeWordIndex];
                    break;
                case 0xF9:
                    D_80196A9A = (u8) registers->words[writeWordIndex];
                    break;
                case 0xFA:
                    D_80197B08 = (s16) registers->words[writeWordIndex];
                    break;
                case 0xFB:
                    g_battle_clash_descriptor.flags = (u8) registers->words[writeWordIndex];
                    break;
                case 0xFD:
                    g_battle_side1_source.squad_index = (u8) registers->words[writeWordIndex];
                    break;
                case 0xFE:
                    g_battle_side0_source.squad_index = (u8) registers->words[writeWordIndex];
                    break;
                case 0xFF:
                    /*
                     * Store only the low byte of the word, bypassing the 0 through
                     * 100 clamp in chaos_frame_adjust.
                     */
                    g_chaos_frame = (u8) registers->words[writeWordIndex];
                    break;
                /*
                 * These selectors never return to the fetch loop. They include the
                 * random source, calendar fields and terrain byte.
                 */
                case 0xEA:
                case 0xF1:
                case 0xF2:
                case 0xF3:
                case 0xF4:
                case 0xF5:
                case 0xF6:
                case 0xF7:
                case 0xF8:
                case 0xFC:
                default:
                    for (;;) {
                    }
                }
                break;
            }
            words = frame.words;
            {
                u8 operand = frame.instruction.operand;
                writeObjectWord = &words[operand & 7];
                writeSelectorKind = operand & 0xF8;
            }
            /*
             * Selectors below 8 also stall. Selectors 8 through 15 pass w7 and a
             * signed index. Other callbacks receive the signed index, zero and the
             * value.
             */
            switch (writeSelectorKind) {
            case 0:
                for (;;) {
                }
            case 8:
                ((EventIndexedWriteFn)sEventCallbacks[EVENT_WRITE_BASE + 1].write)(frame.words[7], (s16) *writeObjectWord, registers->words[writeWordIndex]);
                break;
            default: {
                s32 argument = (s16)*writeObjectWord;
                u32 selector = (u8)((volatile struct EventInstruction *)&frame.instruction)->operand;
                u32 value = registers->words[writeWordIndex];
                EventWriteFn write = (&sEventCallbacks[EVENT_WRITE_BASE])[selector >> 3].write;
                write(argument, 0, value);
                break;
            }
            }
            break;
        }
        /*
         * 0x78 through 0x7F use a second read table below 0xE5. Above that range only
         * 0xFD, 0xFE and 0xFF change the destination.
         */
        case 0x78:
        case 0x79:
        case 0x7A:
        case 0x7B:
        case 0x7C:
        case 0x7D:
        case 0x7E:
        case 0x7F:
            readWordIndex = (u8)frame.instruction.opcode & 7;
            readIndexOrSelector = (u8)frame.instruction.operand;
            callbackSelector = readIndexOrSelector & 0xFF;
            if (callbackSelector >= 0xE5U) {
                /*
                 * The three clock selectors return stage hours, minutes and seconds in that
                 * order.
                 */
                switch (callbackSelector) {
                case 0xFD:
                    registers->words[readWordIndex] = D_80196A2C_hours;
                    break;
                case 0xFE:
                    registers->words[readWordIndex] = (u16) g_stage_clock_minute;
                    break;
                case 0xFF:
                    registers->words[readWordIndex] = D_80196A2F;
                    break;
                }
            } else {
                readArgument = ((s16 *)frame.words)[readIndexOrSelector & 7];
                readCallback = (&sEventCallbacks[EVENT_INVENTORY_READ_BASE])[(u32)readIndexOrSelector >> 3].read;
                readIndexOrSelector = 0;
            invoke_read_callback:
                /*
                 * Both read tables converge here. Keep the low halfword of the
                 * callback result.
                 */
                registers->words[readWordIndex] = readCallback(readArgument, readIndexOrSelector);
            }
            break;
        /*
         * 0x80 through 0x87 use the second write table. Selectors at least 0xE5 do
         * nothing.
         */
        case 0x80:
        case 0x81:
        case 0x82:
        case 0x83:
        case 0x84:
        case 0x85:
        case 0x86:
        case 0x87: {
            u8 opcode = ((volatile struct EventInstruction *)&frame.instruction)->opcode;
            u32 selector = (u8)frame.instruction.operand;
            s32 index = (u32)opcode & 7;
            s32 argument;
            s32 value;
            EventWriteFn writer;
            if (selector < 0xE5U) {
                argument = ((s16 *)frame.words)[selector & 7];
                value = registers->words[index];
                writer = D_8018F2C0[selector >> 3];
                writer(argument, 0, value);
            }
            break;
        }
        /* Replace the high byte of the selected word and retain its low byte. */
        case 0x88:
        case 0x89:
        case 0x8A:
        case 0x8B:
        case 0x8C:
        case 0x8D:
        case 0x8E:
        case 0x8F:
        {
            u8 index = (u8)frame.instruction.opcode & 7;
            registers->words[index] = (u8)registers->words[index] + ((u8)frame.instruction.operand << 8);
        }
            break;
        /*
         * 0x90 through 0x97 combine two words and store a 16 bit result. The
         * operand's upper five bits choose AND, OR, add, subtract, multiply, divide
         * or remainder in order from 0 to 6. Other codes leave the word alone.
         */
        case 0x90:
        case 0x91:
        case 0x92:
        case 0x93:
        case 0x94:
        case 0x95:
        case 0x96:
        case 0x97:
            arithmeticSourceIndex = (u8)frame.instruction.operand & 7;
            arithmeticWordIndex = (u8)frame.instruction.opcode & 7;
            arithmeticOperation = (u8)frame.instruction.operand >> 3;
            switch (arithmeticOperation) {
            case 0:
                registers->words[arithmeticWordIndex] &= registers->words[arithmeticSourceIndex];
                break;
            case 1:
                registers->words[arithmeticWordIndex] |= registers->words[arithmeticSourceIndex];
                break;
            case 2:
                registers->words[arithmeticWordIndex] += registers->words[arithmeticSourceIndex];
                break;
            case 3:
                registers->words[arithmeticWordIndex] -= registers->words[arithmeticSourceIndex];
                break;
            case 4:
                registers->words[arithmeticWordIndex] *= registers->words[arithmeticSourceIndex];
                break;
            case 5: {
                u32 dividend;
                u32 divisor;
                u16 *right;
                /*
                 * The 32 halfword displacement skips savedCursor. Division and
                 * remainder widen unsigned words to u32 and require a nonzero
                 * divisor.
                 */
                quotientDestination = (u16 *)((arithmeticWordIndex * 2) + (u32)registers);
                right = (u16 *)((arithmeticSourceIndex * 2) + (u32)registers);
                dividend = ((volatile u16 *)quotientDestination)[32];
                divisor = ((volatile u16 *)right)[32];
                dividend = dividend / divisor;
                quotientDestination[32] = dividend;
                break;
            }
            case 6: {
                u32 dividend;
                u32 divisor;
                u16 *right;
                remainderDestination = (u16 *)((arithmeticWordIndex * 2) + (u32)registers);
                right = (u16 *)((arithmeticSourceIndex * 2) + (u32)registers);
                dividend = ((volatile u16 *)remainderDestination)[32];
                divisor = ((volatile u16 *)right)[32];
                divisor = dividend % divisor;
                remainderDestination[32] = divisor;
                break;
            }
            }
            break;
        /*
         * 0x98 through 0x9F use the same operations with a five bit immediate. The
         * top three bits select the operation. Code 7 does nothing. Division and
         * remainder need an immediate other than zero.
         */
        case 0x98:
        case 0x99:
        case 0x9A:
        case 0x9B:
        case 0x9C:
        case 0x9D:
        case 0x9E:
        case 0x9F:
            arithmeticImmediate = (u8)frame.instruction.operand & 0x1F;
            immediateWordIndex = (u8)frame.instruction.opcode & 7;
            immediateOperation = (u8)frame.instruction.operand >> 5;
            switch (immediateOperation) {
            case 0:
                registers->words[immediateWordIndex] &= arithmeticImmediate;
                break;
            case 1:
                registers->words[immediateWordIndex] |= arithmeticImmediate;
                break;
            case 2:
                registers->words[immediateWordIndex] += arithmeticImmediate;
                break;
            case 3:
                registers->words[immediateWordIndex] -= arithmeticImmediate;
                break;
            case 4:
                registers->words[immediateWordIndex] *= arithmeticImmediate;
                break;
            case 5:
                registers->words[immediateWordIndex] /= arithmeticImmediate;
                break;
            case 6:
                registers->words[immediateWordIndex] %= arithmeticImmediate;
                break;
            }
            break;
        /*
         * Conditional branches use only w0 through w3. High nibbles A through F test
         * equality, inequality, greater, less, greater or equal, and less or equal.
         * Ordered tests treat both words as signed halfwords.
         */
        case 0xA1:
        case 0xA2:
        case 0xA3:
        case 0xA6:
        case 0xA7:
        case 0xAB:
            /*
             * For low nibbles 1, 2, 3, 6, 7 and B, bits 2 and 3 select the left word
             * and bits 0 and 1 select the right word.
             */
            if (registers->words[((u8)frame.instruction.opcode & 0xC) >> 2] == registers->words[(u8)frame.instruction.opcode & 3]) {
                *programCursor = (u16)(*programCursor + (s8)frame.instruction.operand);
            }
            break;
        case 0xAC:
        case 0xAD:
        case 0xAE:
        case 0xAF:
            /*
             * Low nibbles C through F compare the word selected by bits 0 and 1
             * against zero.
             */
            if (registers->words[(u8)frame.instruction.opcode & 3] == 0) {
                *programCursor = (u16)(*programCursor + (s8)frame.instruction.operand);
            }
            break;
        case 0xB1:
        case 0xB2:
        case 0xB3:
        case 0xB6:
        case 0xB7:
        case 0xBB:
            if (registers->words[((u8)frame.instruction.opcode & 0xC) >> 2] != registers->words[(u8)frame.instruction.opcode & 3]) {
                *programCursor = (u16)(*programCursor + (s8)frame.instruction.operand);
            }
            break;
        case 0xBC:
        case 0xBD:
        case 0xBE:
        case 0xBF:
            if (registers->words[(u8)frame.instruction.opcode & 3] != 0) {
                *programCursor = (u16)(*programCursor + (s8)frame.instruction.operand);
            }
            break;
        case 0xC1:
        case 0xC2:
        case 0xC3:
        case 0xC6:
        case 0xC7:
        case 0xCB: {
            u8 opcode = frame.instruction.opcode;
            /*
             * These are byte offsets into the frame. Reading halfword 32 from each
             * address reaches the selected word past the shared stack.
             */
            u32 firstOffset = (opcode & 0xC) >> 1;
            const s16 *first = (const s16 *)(firstOffset + (u32)registers);
            u32 secondOffset = (opcode & 3) * 2;
            const s16 *second = (const s16 *)(secondOffset + (u32)registers);
            s32 left = first[32];
            s32 right = second[32];
            if (right < left) {
                *programCursor = (u16)(*programCursor + (s8)frame.instruction.operand);
            }
            break;
        }
        case 0xCC:
        case 0xCD:
        case 0xCE:
        case 0xCF:
            if ((s16)registers->words[(u8)frame.instruction.opcode & 3] > 0) {
                *programCursor = (u16)(*programCursor + (s8)frame.instruction.operand);
            }
            break;
        case 0xD1:
        case 0xD2:
        case 0xD3:
        case 0xD6:
        case 0xD7:
        case 0xDB: {
            u8 opcode = frame.instruction.opcode;
            u32 firstOffset = (opcode & 0xC) >> 1;
            const s16 *first = (const s16 *)(firstOffset + (u32)registers);
            u32 secondOffset = (opcode & 3) * 2;
            const s16 *second = (const s16 *)(secondOffset + (u32)registers);
            s32 left = first[32];
            s32 right = second[32];
            if (left < right) {
                *programCursor = (u16)(*programCursor + (s8)frame.instruction.operand);
            }
            break;
        }
        case 0xDC:
        case 0xDD:
        case 0xDE:
        case 0xDF:
            if ((s16)registers->words[(u8)frame.instruction.opcode & 3] < 0) {
                *programCursor = (u16)(*programCursor + (s8)frame.instruction.operand);
            }
            break;
        case 0xE1:
        case 0xE2:
        case 0xE3:
        case 0xE6:
        case 0xE7:
        case 0xEB: {
            u8 opcode = frame.instruction.opcode;
            u32 firstOffset = (opcode & 0xC) >> 1;
            const s16 *first = (const s16 *)(firstOffset + (u32)registers);
            u32 secondOffset = (opcode & 3) * 2;
            const s16 *second = (const s16 *)(secondOffset + (u32)registers);
            s32 left = first[32];
            s32 right = second[32];
            if (left >= right) {
                *programCursor = (u16)(*programCursor + (s8)frame.instruction.operand);
            }
            break;
        }
        case 0xEC:
        case 0xED:
        case 0xEE:
        case 0xEF:
            if ((s16)registers->words[(u8)frame.instruction.opcode & 3] >= 0) {
                *programCursor = (u16)(*programCursor + (s8)frame.instruction.operand);
            }
            break;
        case 0xF1:
        case 0xF2:
        case 0xF3:
        case 0xF6:
        case 0xF7:
        case 0xFB: {
            u8 opcode = frame.instruction.opcode;
            u32 firstOffset = (opcode & 0xC) >> 1;
            const s16 *first = (const s16 *)(firstOffset + (u32)registers);
            u32 secondOffset = (opcode & 3) * 2;
            const s16 *second = (const s16 *)(secondOffset + (u32)registers);
            s32 left = first[32];
            s32 right = second[32];
            if (right >= left) {
                *programCursor = (u16)(*programCursor + (s8)frame.instruction.operand);
            }
            break;
        }
    shift_records:
            /*
             * 0x15 moves rows through index 119 forward by one. In a full table this
             * discards the former last row.
             */
            memmove_0002cc00(recordSlot + 1, recordSlot, (0x78 - recordIndex) * sizeof(*recordSlot));
    insert_record:
            /* Leave the second byte untouched. Only the year keeps all 16 input bits. */
            recordSlot->unk00[0] = (u8)frame.instruction.operand;
            recordSlot->hi = frame.words[0];
            recordSlot->mid = (u8)frame.words[1];
            recordSlot->lo = (u8)frame.words[2];
            break;
        case 0xFC:
        case 0xFD:
        case 0xFE:
        case 0xFF:
            if ((s16)registers->words[(u8)frame.instruction.opcode & 3] <= 0) {
                *programCursor = (u16)(*programCursor + (s8)frame.instruction.operand);
            }
            break;
        case 0x01:
            /*
             * 0x01 and all taken short branches add a signed byte before the common
             * increment. An offset of -1 therefore repeats the current instruction.
             */
            *programCursor = (u16)(*programCursor + (s8)frame.instruction.operand);
        default:
            break;
        }
    next_instruction:
        /*
         * A normal step or an unhandled opcode advances by one instruction, wrapping
         * at 16 bits.
         */
        *programCursor = (u16)(*programCursor + 1);
    }
}

/* === Group selection and phase changes === */

/*
 * Run the groups in the low six active mask bits, using the secondary program in
 * phase 0 and the primary in phase 1. A request can return the context result or
 * restart dispatch. A completed scan returns 8 for saved bit 0x08 and zero otherwise.
 */
s32 func_00047a94(void)
{
    s32 pending_flags;
    volatile s32 *active_flags;
    s32 script_base;
    union EndMarker end_marker;
    s8 *timer_ptr;
    s8 *step_index_ptr;
    s32 one;
    s32 two;
    s8 *state_index;
    s32 group_base;
    s32 step_result;
    s32 current_flags;
    u32 requested_flags;
    u8 next_step;
    s32 state_choice;
    volatile s32 *flags_temp;
    volatile u8 *phase_flag;
    s32 tail_one;
    s32 remaining_flags;
    void *request_handler_address;

    request_handler_address = &&handle_request;

    for (;;) {
        if (D_80197B03 == 0) {
            script_base = (s32)D_80197B1C;
        } else {
            script_base = (s32)D_80197B18;
        }

        flags_temp = &D_80197B0C;
        if (*flags_temp & 0x3F) {
            /*
             * The mask is at context offset +0x0C, the group and step at +0 and +1.
             * timer_ptr addresses the instruction cursor at +4.
             */
            state_index = (s8 *)flags_temp - 0xC;
            step_index_ptr = (s8 *)flags_temp - 0xB;
            one = 1;
            two = 2;
            timer_ptr = (s8 *)flags_temp - 8;
            active_flags = flags_temp;

        select_group:
            /*
             * Both levels store byte offsets from script_base. A step offset of 0xFFFF
             * ends the group.
             */
            group_base = script_base + *(u16 *)(script_base + (*(u8 *)state_index * 2));
            if (*(u16 *)(group_base + (*(u8 *)(state_index + 1) * 2)) != 0xFFFF) {
                end_marker.bits.padding = 0;
                end_marker.bits.value = 0xFFFF;

            run_step:
                step_result = story_event_run_program(
                    script_base + *(u16 *)(group_base + (*(u8 *)step_index_ptr * 2)));
                /*
                 * Status 1 handles a request. Status 2 reselects the script immediately
                 * without changing step or cursor here.
                 */
                if (step_result != one) {
                    if (step_result == two) {
                        continue;
                    }
                    goto advance_step;
                }

            handle_request:
                /*
                 * A nonzero selector leaves the programs in place and returns the result
                 * at +0x14.
                 */
                if (D_801936A8 != 0) {
                    goto return_pending_result;
                }
                resource_free(D_80197B18);
                resource_free(D_80197B1C);
                D_80197B18 = 0;
                D_80197B1C = 0;
                /*
                 * Clear the primary directory index, reload both programs and resume with
                 * active mask 1.
                 */
                *(s16 *)(step_index_ptr + 5) = 0;
                story_event_reload_programs();
                *(s32 *)(step_index_ptr + 0xB) = one;
                return story_event_resume_dispatch();

            advance_step:
                /*
                 * A completed step resets the cursor. The byte increment wraps a step of
                 * 0xFF back to zero.
                 */
                *(s16 *)timer_ptr = 0;
                next_step = *(u8 *)(timer_ptr - 3) + 1;
                /* KMC barrier: boosts timer_ptr loop-depth weight so timer_ptr gets $s4 and step_index_ptr gets $s5 */
                do {
                    *(u8 *)(timer_ptr - 3) = next_step;
                } while (0);
                if (*(u16 *)(group_base + ((next_step & 0xFF) * 2)) != end_marker.whole) {
                    goto run_step;
                }
            }
            /*
             * Clear the row's signed table mask, then select the lowest remaining bit
             * among 0x01 through 0x20.
             */
            *active_flags &= ~D_8018F2F8[*((u8 *)active_flags - 0xC)];
            current_flags = D_80197B0C;
            if (current_flags & 1) {
                D_80197B00.row = 0;
            } else if (current_flags & 2) {
                *((s8 *)active_flags - 0xC) = one;
            } else if (current_flags & 4) {
                *((s8 *)active_flags - 0xC) = two;
            } else if (current_flags & 8) {
                state_choice = 3;
                *((s8 *)active_flags - 0xC) = state_choice;
            } else if (current_flags & 0x10) {
                state_choice = 4;
                *((s8 *)active_flags - 0xC) = state_choice;
            } else if (current_flags & 0x20) {
                state_choice = 5;
                *((s8 *)active_flags - 0xC) = state_choice;
            }

            remaining_flags = D_80197B0C;
            D_80197B01 = 0;
            D_80197B04 = 0;
            if (remaining_flags & 0x3F) {
                goto select_group;
            }
        }
        phase_flag = &D_80197B03;
        tail_one = 1;
        if (*phase_flag != 0) {
            break;
        }
        /*
         * After phase 0 replay the saved mask from +0x10 against the primary program,
         * starting at step and cursor zero.
         */
        /* KMC barrier: preserves CSE register split between D_80197B10 copy and 6-way bit scan */
        do {
            pending_flags = D_80197B10;
        } while (0);
        *phase_flag = tail_one;
        D_80197B0C = pending_flags;
        requested_flags = D_80197B10;

        if (requested_flags & 1) {
            D_80197B00.row = 0;
        } else if (requested_flags & 2) {
            D_80197B00.row = tail_one;
        } else if (requested_flags & 4) {
            D_80197B00.row = 2;
        } else if (requested_flags & 8) {
            D_80197B00.row = 3;
        } else if (requested_flags & 0x10) {
            D_80197B00.row = 4;
        } else if (requested_flags & 0x20) {
            D_80197B00.row = 5;
        }

        D_80197B01 = 0;
        D_80197B04 = 0;
    }

    /*
     * Saved bit 0x08 forces scene 0x8000 and the fallback request 0xFFFE.
     * Otherwise supply that fallback only when the scene ID is zero.
     */
    if (!(D_80197B10 & 8)) {
        goto finish_request;
    }
    D_8018F1A0 = 0x8000;
    D_8018F1A2 = story_event_map_scene_request(0xFF);
    return D_80197B10 & 8;

return_pending_result:
    return *(s32 *)(step_index_ptr + 0x13);

finish_request:
    if (D_8018F1A0 == 0) {
        D_8018F1A2 = story_event_map_scene_request(0xFF);
    }
    return 0;
}

/* === World map script selection === */

/*
 * Reset the cursor and use the low seven selector bits as a program entry index.
 * Exact requests 1 and 0x40 choose primary and secondary respectively. Request 0x80
 * runs secondary and clears D_801936A8. Other values return zero.
 */
s32 story_event_run_world_map_entry(void)
{
    s32 request;
    s32 result;
    u8 *program;
    u8 *entry;
    s32 index;

    request = D_80197B0C;
    D_80197B04 = 0;
    if (request == 1) {
        index = D_80196A9A & 0x7F;
        program = (u8 *)D_80197B18;
        entry = program + ((u16 *)program)[index];
    } else if (request == 0x40) {
        index = D_80196A9A & 0x7F;
        program = (u8 *)D_80197B1C;
        /* Convert the indexed halfword byte offset to an entry address. */
        entry = program + ((u16 *)program)[index];
    } else if (request == 0x80) {
        index = D_80196A9A & 0x7F;
        program = (u8 *)D_80197B1C;
        result = story_event_run_program((s32)(program + ((u16 *)program)[index]));
        /*
         * This request returns the interpreter status directly, even for a nonzero
         * result.
         */
        D_801936A8 = 0;
        return result;
    } else {
        return 0;
    }

    result = story_event_run_program((s32)entry);
    if (result == 0) {
        return 0;
    }
    /*
     * A nonzero result for 1 or 0x40 reloads both programs. Dispatch mask 1 but
     * return the original status.
     */
    resource_free((u8 *)D_80197B18);
    resource_free((u8 *)D_80197B1C);
    D_80197B18 = 0;
    D_80197B1C = 0;
    story_event_reload_programs();
    func_0004813C(1);
    return result;
}
