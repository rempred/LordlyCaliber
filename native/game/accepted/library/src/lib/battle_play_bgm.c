#include "game/battle_clash.h"
#include "game/character_record.h"
#include "game/sound_channel_table.h"

extern SoundChannel g_bgm_sound_channel;
int battle_is_special_encounter(void);
extern u8 D_801E5AC0[], D_801E5AD8[], D_801969BA[];
#define STAGE (*(u8 *)0x801936A7)
#define SQUAD_LEADER(i) (((u8 *)0x801971F2)[(i) * 25])
#define CLASS(i) (((CharacterRecord *)0x80195560)[i].primary_class_id)
#define PLAY(id) D_800EA6B0(&g_bgm_sound_channel, id, 10)

void battle_play_bgm(void)
{
    int class_id = CLASS(SQUAD_LEADER((&g_battle_side0_source)[1].squad_index));
    int special = battle_is_special_encounter();
    int i;
    if (class_id == 0x87) {
        PLAY(31);
    } else if (special) {
        /* The first two lists contain stage and class pairs. */
        for (i = 0; (unsigned)i < 22; i++)
            if (STAGE == D_801E5AC0[i * 2] &&
                class_id == D_801E5AC0[i * 2 + 1]) {
                PLAY(29);
                return;
            }
        for (i = 0; (unsigned)i < 24; i++)
            if (STAGE == D_801E5AD8[i * 2] &&
                class_id == D_801E5AD8[i * 2 + 1]) {
                PLAY(30);
                return;
            }
        PLAY(28);
    } else {
        int legion_flags = 0x80;
        BattleSideSource *group = &g_battle_side0_source;
        u8 *squads = D_801969BA;
        int offset = 0;
        for (i = 0; i < 10; squads += 11, i++, offset += 11) {
            u8 *slot;
            if ((((u8 *)0x801969B9)[offset] & 0x81) == legion_flags) {
                int group_index = group->squad_index;
                slot = squads;
                do {
                    if (*slot == group_index) {
                        PLAY(27);
                        return;
                    }
                } while (++slot < squads + 5);
            }
        }
        PLAY(26);
    }
}
