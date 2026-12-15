/*
 * Battle movement durations and story event results
 *
 * Turn resolution uses these durations to place movement and contact commands. The four
 * travel queries read BattleRosterRecord class words and measure paths in the XZ plane with
 * Y fixed at zero. Each returns a truncated count in stream time units. None advances the
 * actor or guards against zero speed.
 *
 * To change pace, inspect battle_art_get_movement_speed_0 and
 * battle_art_get_movement_speed_1 in battle_art_tables.c. The pointer at 0x801D0698 selects
 * a table of byte pairs. Divide byte 0 by 16.0f for approach speed and byte 1 by 16.0f for
 * return speed. For contact spacing, the pointer at 0x801D068C selects a second table. Only
 * the target variants subtract these adjustments.
 *
 * The last routine writes the roster back and queries the story event programs. Its 0x10 is
 * a request mask, separate from the result flags it returns.
 */
#include "common/types.h"
#include "game/battle_roster_record.h"

float vec3_distance(const float origin[3], const float destination[3]);
float battle_art_get_movement_speed_0(int sourceArt, int ownerContext);
int battle_formation_row_to_world_x(int value);
int battle_formation_column_to_world_z(int value);
unsigned char battle_art_get_source_distance_adjustment(int sourceArt, int ownerContext);
unsigned char battle_art_get_target_distance_adjustment(int sourceArt, int ownerContext);
float battle_art_get_movement_speed_1(int sourceArt, int ownerContext);
void battle_roster_write_back_members(void);
void story_event_reload_programs(void);
s32 func_0004813C(s32 value);
void story_event_free_programs(void);

/* === Approach timing === */
/*
 * Return the distance from (x0, z0) to (x1, z1) divided by the moving actor's approach
 * speed. Both endpoints are world coordinates.
 */
int battle_actor_compute_approach_time(BattleRosterRecord *actor, int x0, int z0, int x1, int z1)
{
    float origin[3];
    float destination[3];
    float distance;
    int combined_bits;

    /* Pinned GCC needs this equivalent word identity to retain the incoming
     * integer in a general register. The plain form uses a direct COP1 load
     * and is eight bytes shorter than retail. */
    combined_bits = z1 | x1;
    z1 = combined_bits & z1;

    origin[0] = (float)x0;
    origin[1] = 0.0f;
    origin[2] = (float)z0;
    destination[0] = (float)x1;
    destination[1] = 0.0f;
    destination[2] = (float)z1;
    distance = vec3_distance(origin, destination);
    /*
     * Use the primary speed byte if its related class matches the secondary class and the
     * byte is not 0xFF. Otherwise use the secondary class entry.
     */
    distance /= battle_art_get_movement_speed_0(actor->primary_class_id.word, actor->secondary_class_id.word);
    return (int)distance;
}

/*
 * From (x, z), measure to the target formation. Return (distance minus both spacings)
 * divided by approach speed, truncated toward zero. Short paths can yield a negative time.
 */
int battle_actor_compute_target_approach_time(BattleRosterRecord *actor, BattleRosterRecord *target, int x, int z)
{
    float origin[3];
    float destination[3];
    int target_x;
    int target_z;
    unsigned char source_adjustment;
    unsigned char target_adjustment;
    int adjustment;
    float distance;

    /* One formation step is 0x26 units on either axis. Row 4 and column 1 map to zero. */
    target_x = battle_formation_row_to_world_x(target->formation_row);
    target_z = battle_formation_column_to_world_z(target->formation_column);
    source_adjustment = battle_art_get_source_distance_adjustment(actor->primary_class_id.word, actor->secondary_class_id.word);
    target_adjustment = battle_art_get_target_distance_adjustment(target->primary_class_id.word, target->secondary_class_id.word);
    /* Add the source byte from slot 0 to the target byte from slot 1 as integers. */
    adjustment = (int)source_adjustment + (int)target_adjustment;
    origin[0] = (float)x;
    origin[1] = 0.0f;
    origin[2] = (float)z;
    destination[0] = (float)target_x;
    destination[1] = 0.0f;
    destination[2] = (float)target_z;
    distance = vec3_distance(origin, destination);
    distance -= (float)adjustment;
    distance /= battle_art_get_movement_speed_0(actor->primary_class_id.word, actor->secondary_class_id.word);
    return (int)distance;
}

/* === Return timing === */
/*
 * Measure from (x1, z1) back to (x0, z0) and divide by the actor's return speed. This path
 * ignores formation spacing.
 */
int battle_actor_compute_return_time(BattleRosterRecord *actor, int x0, int z0, int x1, int z1)
{
    float destination[3];
    float origin[3];
    float distance;
    int combined_bits;

    /* The plain form loads the fifth integer directly through COP1 and is
     * eight bytes short. Reuse the equivalent word identity proven for the
     * corresponding incoming argument in battle_actor_compute_approach_time. */
    combined_bits = z1 | x1;
    z1 = combined_bits & z1;

    destination[0] = (float)x1;
    destination[1] = 0.0f;
    destination[2] = (float)z1;
    origin[0] = (float)x0;
    origin[1] = 0.0f;
    origin[2] = (float)z0;
    distance = vec3_distance(destination, origin);
    distance /= battle_art_get_movement_speed_1(actor->primary_class_id.word, actor->secondary_class_id.word);
    return (int)distance;
}

/*
 * Use the supplied column and row even if the target has since moved. Return the distance
 * from (x, z) to that position minus both spacings, divided by the actor's return speed and
 * truncated toward zero.
 */
int battle_actor_compute_target_return_time(BattleRosterRecord *actor, BattleRosterRecord *target, int formation_column, int formation_row, int x, int z)
{
    float origin[3];
    float destination[3];
    int target_x;
    int target_z;
    unsigned char source_adjustment;
    unsigned char target_adjustment;
    int adjustment;
    float distance;

    /* Callers pass column first, but the row supplies X. */
    target_x = battle_formation_row_to_world_x(formation_row);
    target_z = battle_formation_column_to_world_z(formation_column);
    origin[0] = (float)x;
    origin[1] = 0.0f;
    origin[2] = (float)z;
    destination[0] = (float)target_x;
    destination[1] = 0.0f;
    destination[2] = (float)target_z;
    distance = vec3_distance(origin, destination);
    /* The target still supplies its class pair for spacing at the saved position. */
    source_adjustment = battle_art_get_source_distance_adjustment(actor->primary_class_id.word, actor->secondary_class_id.word);
    target_adjustment = battle_art_get_target_distance_adjustment(target->primary_class_id.word, target->secondary_class_id.word);
    adjustment = (int)source_adjustment + (int)target_adjustment;
    distance -= (float)adjustment;
    distance /= battle_art_get_movement_speed_1(actor->primary_class_id.word, actor->secondary_class_id.word);
    return (int)distance;
}

/* === Result query === */
/*
 * Write back roster members before evaluating request 0x10. Return the full signed event
 * result after freeing the programs. Turn resolution stores its low half in the scene's
 * result_flags.
 */
s32 battle_write_back_and_query_result_flags(void)
{
    s32 result;

    battle_roster_write_back_members();
    story_event_reload_programs();
    /* With an active event context this request selects row 4. */
    result = func_0004813C(0x10);
    story_event_free_programs();
    return result;
}

const char D_801E675C[52] = "%s became %s.\000\000\000%s fled.\000\000\000\000%s has regenerated.";

static u8 s_pad_801E6FAC[4] = { 0 };
