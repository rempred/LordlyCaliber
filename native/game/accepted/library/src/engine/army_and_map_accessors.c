/*
 * Army, stage and world map accessors
 *
 * These small routines expose stored fields to gameplay code. CharacterRecord56 uses
 * a 0x38 stride on the player side and CharacterRecord uses 0x34 on the scenario
 * side. SquadRecord spans 0x19 bytes. The indexed reads and writes rely on callers to
 * supply valid rows and slots.
 *
 * To change site control, review the 0x02 and 0x04 tests along with
 * stage_site_clear_control_flags and its 0xFFF9 mask. Edit world_map_set_node_kind
 * and world_map_set_path_flag for the packed world map fields. A whole byte write
 * through squad_set_flags replaces every squad flag.
 */

#include "game/army_records.h"
#include "game/character_record.h"
#include "game/stage_map_command_data.h"

/* Fixed addresses keep these table accesses free of symbol relocations. */
#define RECORDS_80193BC0 ((CharacterRecord56 *)0x80193BC0)
#define RECORDS_80195560 ((CharacterRecord *)0x80195560)
#define SQUADS_801971F0  ((SquadRecord *)0x801971F0)
#define LOCATIONS_801951B0 ((MapLocation *)0x801951B0)

s32 event_flag_test(s16 flag);
s32 world_map_test_path_flag(s32 a);
int func_0005c110(int index);
void event_flag_set(s32 flag, s32 value);
void world_map_set_node_kind(u8 a, u8 b);
void world_map_set_path_flag(u8 a, u8 b);

/* === Squad members and player characters === */

/*
 * Return the member ID in slot 0 through 4 of squad. The ID can also index a soldier
 * pool.
 */
u8 squad_get_member_index(s32 squad, s32 slot)
{
    return g_squad_records[squad].members[slot];
}

/* Return current player HP at +0x18. Maximum HP is the preceding halfword. */
unsigned short character_get_player_hp(int index)
{
    return RECORDS_80193BC0[index].record.hp;
}

/* Return the player row's primary class ID at +0x11. */
unsigned char character_get_player_primary_class_id(int index)
{
    return RECORDS_80193BC0[index].record.primary_class_id;
}

/* Return the player row's secondary class ID at +0x12. */
unsigned char character_get_player_secondary_class_id(int index)
{
    return RECORDS_80193BC0[index].record.secondary_class_id;
}

/* Return all status bits at +0x33, including squad leader 0x02 and petrified 0x04. */
unsigned char character_get_player_status_flags(int index)
{
    return RECORDS_80193BC0[index].record.status_flags;
}

/* Return the gender byte at +0x14 of the indexed player row. */
unsigned char character_get_player_gender(int index)
{
    return RECORDS_80193BC0[index].record.gender;
}

/* === Scenario characters === */

/* Return current HP at +0x18 of the indexed scenario row. */
unsigned short character_get_scenario_hp(int index)
{
    return RECORDS_80195560[index].hp;
}

/* Return the scenario row's primary class ID at +0x11. */
unsigned char character_get_scenario_primary_class_id(int index)
{
    return RECORDS_80195560[index].primary_class_id;
}

/* Return the scenario row's secondary class ID at +0x12. */
unsigned char character_get_scenario_secondary_class_id(int index)
{
    return RECORDS_80195560[index].secondary_class_id;
}

/* Return the entire status byte at +0x33 of the scenario row. */
unsigned char character_get_scenario_status_flags(int index)
{
    return RECORDS_80195560[index].status_flags;
}

/* Return the gender byte at +0x14 of the scenario row. */
unsigned char character_get_scenario_gender(int index)
{
    return RECORDS_80195560[index].gender;
}

/* === Event and squad state === */

/*
 * Narrow flag to a signed halfword and return its event test. Negative values invert
 * the result for the corresponding positive index.
 */
s32 event_flag_test_word_argument(s32 flag)
{
    return event_flag_test(flag);
}

/* Return all flags at +1 of the indexed squad, including deployment bit 0x04. */
unsigned char squad_get_flags(int squad)
{
    return SQUADS_801971F0[squad].flags;
}

/* === Soldier pools === */

/*
 * Return player soldier HP by member ID. All four pool accessors take IDs 100 through
 * 219, corresponding to slots 0 through 119 in BattleSoldierPool.
 */
unsigned short army_get_player_soldier_hp(int index)
{
    /* The adjusted base makes ID 100 read 0x80190F84. ID 99 would read maximum HP. */
    return ((u16 *)0x80190EBC)[index];
}

/* Return the player's soldier status byte for the supplied member ID. */
unsigned char army_get_player_soldier_status_flags(int index)
{
    /* The first status byte is 0x80191010 plus 100, at pool offset 0xF4. */
    return ((u8 *)0x80191010)[index];
}

/* Return scenario soldier HP. Member 100 selects the halfword at 0x801953F4. */
unsigned short army_get_scenario_soldier_hp(int index)
{
    return ((u16 *)0x8019532C)[index];
}

/* Return scenario soldier status. Member 100 selects the byte at 0x801954E4. */
unsigned char army_get_scenario_soldier_status_flags(int index)
{
    return ((u8 *)0x80195480)[index];
}

/* === Dialogue and map queries === */

/* Return the result byte at the supplied dialogue index. */
unsigned char dialogue_get_result_byte(int index)
{
    return ((u8 *)0x8019EE40)[index];
}

/* Return 2 when site index has control bit 0x02, otherwise 0. */
int stage_site_get_flag_0x02(int index)
{
    /* MapLocation flags are a halfword at +0x1C in each 0x24 byte row. */
    return LOCATIONS_801951B0[index].flags & 2;
}

/* Return 4 when site index has control bit 0x04, otherwise 0. */
int stage_site_get_flag_0x04(int index)
{
    return LOCATIONS_801951B0[index].flags & 4;
}

/* Return 1 only when both control bits are clear, ignoring all other site flags. */
int stage_site_has_neither_control_flag(int index)
{
    return (LOCATIONS_801951B0[index].flags & 6) == 0;
}

/* Use the low byte of value as a one based path number and return its bit as 0 or 1. */
u8 world_map_read_path_flag_byte(s32 value)
{
    return (u8)world_map_test_path_flag((u8)value);
}

/* === Other indexed reads === */

/* Read an unsigned byte relative to 0x8019367C. func_0004649c writes the same range. */
unsigned char func_00046314(int index)
{
    return ((u8 *)0x8019367C)[index];
}

/* Read an unsigned byte relative to 0x80193681. func_000464ac writes the same range. */
unsigned char func_00046324(int index)
{
    return ((u8 *)0x80193681)[index];
}

/* Return zero unconditionally. */
int func_00046334(void)
{
    return 0;
}

/*
 * Return bit index from the stage flags at D_80197168. The second argument is
 * ignored.
 */
int stage_flag_read_indexed(int index, int unused)
{
    return func_0005c110(index);
}

/* Read the stored player alignment byte at +0x1B without adjusting its range. */
unsigned char character_get_player_alignment(int index)
{
    return RECORDS_80193BC0[index].record.alignment;
}

/* === Squad and event writes === */

/*
 * Replace one member ID. Leave the corresponding position, squad flags and items
 * alone.
 */
void squad_set_member_index(s32 squad, s32 slot, u8 value)
{
    g_squad_records[squad].members[slot] = value;
}

/* Pass arguments one and three to the event setter. Only value 1 sets the bit. */
void event_flag_set_indexed(s32 flag, s32 unused, s32 value)
{
    event_flag_set(flag, value);
}

/* Replace the complete squad flags byte with the bit pattern of the third argument. */
void squad_set_flags(int squad, int unused, signed char value)
{
    SQUADS_801971F0[squad].flags = (u8)value;
}

/* === Site control and world map writes === */

/* Set 0x02 on the site selected by argument three. Preserve 0x04 if already set. */
void stage_site_set_flag_0x02(int unused0, int unused1, int index)
{
    LOCATIONS_801951B0[index].flags |= 2;
}

/* Set 0x04 on the site selected by argument three. Preserve 0x02 if already set. */
void stage_site_set_flag_0x04(int unused0, int unused1, int index)
{
    LOCATIONS_801951B0[index].flags |= 4;
}

/* Clear both control bits on the site selected by argument three. */
void stage_site_clear_control_flags(int unused0, int unused1, int index)
{
    /* 0xFFF9 is the halfword complement of 0x0006. Other flags survive. */
    LOCATIONS_801951B0[index].flags &= 0xFFF9;
}

/*
 * Pass the low bytes of a and b as one based node number and kind. Use kinds 0
 * through 3 to fit the two bit field.
 */
void world_map_write_node_kind_indexed(s32 a, s32 unused, s32 b)
{
    world_map_set_node_kind(a, b);
}

/*
 * Pass the low bytes of a and b as one based path number and value. Use 0 or 1 to
 * keep adjacent bits intact.
 */
void world_map_write_path_flag_indexed(s32 a, s32 unused, s32 b)
{
    world_map_set_path_flag(a, b);
}

/* === Indexed byte and translation writes === */

/* Write the third argument at 0x8019367C plus index. The paired read is unsigned. */
void func_0004649c(int index, int unused, signed char value)
{
    ((s8 *)0x8019367C)[index] = value;
}

/* Write the third argument at 0x80193681 plus index. The paired read is unsigned. */
void func_000464ac(int index, int unused, signed char value)
{
    ((s8 *)0x80193681)[index] = value;
}

/*
 * Store value as a halfword for cutscene translation. story_event_resume_dispatch
 * clears the 0x200 byte translation area.
 */
void cutscene_set_translation_entry(int index, int unused, signed short value)
{
    /* Each entry occupies two bytes, giving 256 indices in that span. */
    ((s16 *)0x80196F60)[index] = value;
}
