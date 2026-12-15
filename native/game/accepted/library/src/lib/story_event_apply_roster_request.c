/*
 * Apply the queued story event roster template or scenario squad transfer.
 * Recount equipment, clear D_8018F320 and check capacity before resuming.
 */
#include "common/bcopy.h"
#include "game/story_roster_request.h"
#include "game/army_records.h"
#include "game/loader_2447a0_entries.h"
#include "game/character_record.h"

extern u16 D_800C4C26, D_8018F1A2;
#include "game/boot_memory_copy.h"
extern s32 func_00249A14(s32 index, s32 option, u8 apply);
extern u16 scenario_transfer_squad_by_class_to_player(u16 classId);
extern void inventory_recount_equipped(void);
extern void story_event_reload_programs(void);
extern s32 story_event_resume_dispatch(void);
extern void story_event_free_programs(void);

static inline s32 count_squads(void)
{
    s32 index, count;
    count = 0;
    for (index = 0; index < 30; index++) {
        count += (g_squad_records[index].flags & 0x81) == 1;
    }
    return count;
}

static inline s32 count_characters(void)
{
    s32 index, count;
    index = 1;
    count = 0;
    for (; index < 100; index++) {
        count += g_player_character_records[index].record.primary_class_id != 0;
    }
    return count;
}

void func_0024A1E0(void)
{
    CharacterRecord56 saved;
    s32 count;
    if (D_8018F320.kind == 1) {
        if (D_8018F320.index == 400) {
            memcpy_aligned(&saved, &g_player_character_records[1], sizeof(saved));
            g_player_character_records[1].record.primary_class_id = 0;
        }
        func_00249A14(D_8018F320.index, D_8018F320.option, 1);
        if (D_8018F320.index == 400) {
            memcpy_aligned(g_player_character_records[1].record.name, saved.record.name, sizeof(saved.record.name));
            g_player_character_records[1].record.element = saved.record.element;
        }
    } else if (D_8018F320.kind == 4) {
        scenario_transfer_squad_by_class_to_player(D_8018F320.index);
    } else {
        func_00249A14(D_8018F320.index, D_8018F320.option, 0);
    }
    inventory_recount_equipped();
    bzero(&D_8018F320, sizeof(D_8018F320));
    count = count_squads();
    if (count >= 30) {
        D_800C4C26 = 0x8006;
        return;
    }
    count = count_characters();
    if (count >= 95) {
        D_800C4C26 = 0x8006;
    } else {
        story_event_reload_programs();
        story_event_resume_dispatch();
        story_event_free_programs();
        D_800C4C26 = D_8018F1A2;
    }
}
