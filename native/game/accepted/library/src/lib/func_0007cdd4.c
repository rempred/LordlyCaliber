#include "game/cold_boot_loader_79730.h"
#include "game/character_record.h"
#include "game/army_records.h"

extern u8 D_80196A9A, D_80196AA6;
extern u8 D_801A7AE2[];
extern u16 D_801A7AF4[][12];
s32 event_flag_test(s16 flag);

void func_0007cdd4(void)
{
    s32 order, i, level, score;
    CharacterRecord56 *characters;
    s32 table = (D_80196A9A & 63) - 1;
    D_80197AF8->squadCount = 0;
    D_80197AF8->field31E = 5;
    D_80197AF8->field31A = D_80197AF8->field31C = 0;
    order = 0;
    characters = g_player_character_records;
    for (; order < 30; order++) {
        int selected = -1;
        u8 id;
        SquadRecord *squad;
        s32 variant, factor;
        for (i = 0; i < 30; i++) {
            if (g_army_squad_order[i] == order) { selected = i; break; }
        }
        if (selected < 0) continue;
        id = selected;
        if (id >= 30) continue;
        squad = &g_squad_records[id];
        if ((squad->flags & 0x81) != 1) continue;
        D_80197AF8->squads[D_80197AF8->squadCount].squad = id;
        {
            CharacterRecord *leader = (CharacterRecord *)((u32)(squad->members[0] * sizeof(*characters)) + (u32)characters);
            variant = D_80196AA6;
            if (variant == 4 && (u32)(leader->primary_class_id - 0x51) < 3 &&
                D_801A7AF4[table][0] && !event_flag_test(D_801A7AF4[table][0] - 0x1D8)) {
                variant = 5;
            }
        }
        level = 0;
        for (i = 0; i < 5; i++) {
            u8 member = squad->members[i];
            CharacterRecord *character;
            s32 memberLevel;
            if (!member) continue;
            if ((u32)(u8)member >= 100u) continue;
            character = (CharacterRecord *)((u32)(member * sizeof(*characters)) + (u32)characters);
            if (!character->hp) continue;
            memberLevel = character->level;
            if (level < memberLevel) level = memberLevel;
        }
        {
            s32 offset = variant * 4;
            offset += table * 24;
            factor = D_801A7AE2[offset];
        }
        if (level < 21) score = level * factor * 2;
        else if (level < 41) score = (level + 20) * factor;
        else score = (level - 20) * factor * 3;
        D_80197AF8->squads[D_80197AF8->squadCount].value = score;
        D_80197AF8->squadCount++;
    }
    D_80197AF8->lastSquad = D_80197AF8->squadCount ? D_80197AF8->squadCount - 1 : 0;
}
