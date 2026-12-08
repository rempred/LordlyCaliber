#include "game/character_record.h"

extern u8 D_801EF3B8[], D_801EF3B0[], D_80196A76[];
extern u16 D_801EF2CC[];
u8 func_000c3900(u8 character, u8 class_id);

void func_000c3dac(void)
{
    s32 character, class_id;
    u16 *entry;
    for (character = 1; character < 100; character++) {
        CharacterRecord *row = &g_player_character_records[character].record;
        s32 primary = row->primary_class_id;
        s32 mapped = D_801EF3B8[primary];
        u8 selected = mapped;
        if (!mapped)
            selected = row->secondary_class_id;
        if ((primary != 0) & (selected < 81U)) {
            class_id = selected;
            if (!(D_80196A76[class_id / 8] & D_801EF3B0[class_id % 8]))
                D_80196A76[class_id / 8] |= D_801EF3B0[class_id % 8];
        }
    }

    entry = D_801EF2CC;
    class_id = 0;
    do {
        if (!(D_80196A76[class_id / 8] & D_801EF3B0[class_id % 8])) {
            for (character = 1; character < 99; character++) {
                if (func_000c3900(character, class_id))
                    D_80196A76[class_id / 8] |= D_801EF3B0[class_id % 8];
            }
        }
        class_id++;
    } while (*entry++ != 0xFFFF);
}
