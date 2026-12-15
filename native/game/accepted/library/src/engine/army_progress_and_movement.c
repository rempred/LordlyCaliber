/*
 * Army progress and movement priority
 *
 * The progress summary combines event flags, two state bytes, the stored play clock
 * and a name from g_player_character_records. Stage callers also use this file to
 * choose one movement type from five members or five squads.
 *
 * To change how much progress counts, edit the initial flag and the limit 5 in
 * army_write_progress_summary. For movement, reorder D_80186FBC or change the seven
 * entry scan and fallback in army_resolve_squad_movement_type.
 */

#include "common/bcopy.h"
#include "game/character_record.h"
#include "game/class_field_lookups.h"

extern u8 D_80196A28[];
extern u8 D_801936AA, D_801936AB;

extern u8 character_find_protagonist_index(void);
extern s32 event_flag_test(s16 index);

/* OB64 text uses \016 (0x0E) to start the narrow font and \017 (0x0F) to end it.
 * The sequence \020c (0x10 followed by c) inserts a narrow space. */
static const char s_strategy_autonomous[16] = "\016Autonomous\017";
static const char s_strategy_attack_strongest[20] = "\016Attack\020cStrongest\017";
static const char s_strategy_attack_leader[20] = "\016Attack\020cLeader\017";
static const char s_strategy_attack_weakest[20] = "\016Attack\020cWeakest\017";

static const u8 D_80186FBC[8] = { 7, 2, 6, 3, 5, 4, 1, 0 };
const u8 *const D_80186FC4[] = {
    (const u8 *)s_strategy_autonomous,
    (const u8 *)s_strategy_attack_strongest,
    (const u8 *)s_strategy_attack_leader,
    (const u8 *)s_strategy_attack_weakest,
};
const EquipmentSelector D_80186FD4[] = {
    class_get_default_equipment_slot_0,
    class_get_default_equipment_slot_1,
    class_get_default_equipment_slot_2,
    class_get_default_equipment_slot_3,
};

/* === Progress summary === */

/*
 * Write through destination offset 0x18, leaving byte 3 alone. Byte 0 counts
 * consecutive set flags starting at 1. A gap stops the count even when later flags
 * are set.
 */
void army_write_progress_summary(u8 *destination)
{
    s16 flag_index = 1;
    const u32 name_size = sizeof(g_player_character_records[0].record.name);
    u8 count;

    /*
     * Terminate the live 17 byte name first. Both lookups assume a primary class in
     * 0x51 through 0x53 exists. A miss would return index 0xFF.
     */
    g_player_character_records[character_find_protagonist_index()].record.name[name_size - 1] = 0;
    bcopy(g_player_character_records[character_find_protagonist_index()].record.name,
          destination + 8, name_size);
    /* Bytes 4 through 7 hold the saved Clock420 value. No timer is sampled here. */
    bcopy(D_80196A28, destination + 4, 4);
    destination[2] = D_801936AA;
    destination[1] = D_801936AB;
    count = 0;
    /* Flags 1, 2 and 4 alone therefore produce a count of 2. */
    for (; flag_index < 5; flag_index++) {
        if (!event_flag_test(flag_index)) {
            break;
        }
        count++;
    }
    destination[0] = count;
}

/* Return the pointer at the supplied byte index without a range check. */
void *func_00040F70(u8 index)
{
    return (void *)D_80186FC4[index];
}

/* === Movement priority === */

/*
 * Return the first table value present among the five arguments, or 7 if none match.
 * Zero participates like any other input. Repeated values carry no extra weight.
 */
s32 army_resolve_squad_movement_type(u8 first, u8 second, u8 third, u8 fourth, u8 fifth)
{
    u8 values[5];
    u32 order_index;
    s32 slot;

    values[0] = first;
    values[1] = second;
    values[2] = third;
    values[3] = fourth;
    values[4] = fifth;
    /*
     * Testing each priority against every slot makes the result independent of slot
     * order.
     */
    for (order_index = 0; order_index < 7; order_index++) {
        const u8 *cursor = values;
        for (slot = 0; slot < 5; slot++) {
            /* A word temporary avoids an extra byte mask in this leaf. */
            u32 value = *cursor++;
            if (value == D_80186FBC[order_index]) {
                return value;
            }
        }
    }
    return 7;
}
