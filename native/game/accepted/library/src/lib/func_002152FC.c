#include "game/sound_mix_calls.h"
#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"
#include "game/character_record.h"
#include "game/sound_channel_table.h"

extern u8 *D_801CE8BC, *D_801CE8C0;
extern u8 D_801976DC, D_801976E8, D_801971F0[][25];
extern SoundChannel D_800EB0B0;
int func_00213B50(void);
void func_00213C60(void);
void func_00213E30(void);
int func_00214560(void);
int func_0020F9AC(int item);
int func_0020BF6C(void);
int func_0020BF7C(void);
int func_0020BF8C(void);
void func_0020BD5C(int state);
int func_0020D444(int hp, int max_hp);
u8 *func_002247CC(int side);
void *battle_roster_lookup_actor(unsigned index);

#define FIELD(type, offset) (*(type *)(D_801CE8BC + (offset)))
#define RESULT FIELD(u16, 0x6068)
#define SQUAD_BYTE(group, offset) (D_801971F0[group][offset])

static inline int check_leader(void)
{
    BattleRosterRecord *leader;
    if (func_0020BF7C() || func_0020BF8C())
        return 0;
    leader = battle_roster_find_first_side_zero_with_flag_9();
    if ((leader && !leader->hp) || battle_actor_has_flag_1(leader)) {
        if ((unsigned)(leader->primary_class_id.word - 81) < 3 &&
            (unsigned)(leader->secondary_class_id.word - 81) < 3)
            return 0;
    }
    return 1;
}

void func_002152FC(int state)
{
    int index, own_count, enemy_count;
    BattleRosterRecord *leader, *actor;
    u8 *legion;
    switch (state) {
    case 0:
    case 1:
    case 4:
    case 5:
    case 6:
    case 10:
    case 11:
    case 12:
        break;
    case 2:
        func_000118c4(1, 0x7FFF);
        func_00213C60();
        {
            u8 *context = D_801CE8BC;
            *(int *)(D_801CE8C0 + 0x814) = 0;
            context[0x608D] = 0;
        }
        FIELD(int, 0x1B0) = 0;
        FIELD(float, 0x1AC) = 259.0f;
        if (func_0020F9AC(31)) {
            FIELD(float, 0x1AC) = 259.0f;
            FIELD(int, 0x1B0) = 3;
        }
        break;
    case 3:
        if (!RESULT)
            D_800EA6B0(&D_800EB0B0, 33, 10);
        else
            D_800EA6B0(&D_800EB0B0, 32, 10);
        break;
    case 7:
        if (!check_leader()) {
            func_0020BD5C(3);
            return;
        }
        break;
    case 8:
        if (func_00214560())
            func_00213E30();
        else {
            func_0020BD5C(7);
            return;
        }
        break;
    case 9:
        own_count = 0;
        leader = battle_roster_find_first_side_one_with_flag_9();
        enemy_count = 0;
        for (index = 0; index < 20; index++) {
            actor = battle_roster_lookup_actor(index);
            if (!actor || battle_actor_has_flag_12(actor) || battle_actor_is_absent_or_has_flag_0(actor) ||
                battle_actor_has_flag_1(actor))
                continue;
            if (battle_actor_is_side_zero(actor))
                own_count++;
            else
                enemy_count++;
        }
        if (func_00213B50() && leader) {
            if (!leader->hp || battle_actor_has_flag_1(leader))
                RESULT = 0;
            else
                RESULT = 1;
        } else if ((!enemy_count) & (!own_count))
            RESULT = 2;
        else if ((!enemy_count) & (own_count != 0))
            RESULT = 0;
        else if ((enemy_count != 0) & (!own_count))
            RESULT = 1;
        else if (SQUAD_BYTE(D_801976DC, 24) != SQUAD_BYTE(D_801976E8, 24) && SQUAD_BYTE(D_801976DC, 24) == 7)
            RESULT = 0;
        else if (SQUAD_BYTE(D_801976DC, 24) != SQUAD_BYTE(D_801976E8, 24) && SQUAD_BYTE(D_801976E8, 24) == 7)
            RESULT = 1;
        else if (SQUAD_BYTE(D_801976DC, 24) == SQUAD_BYTE(D_801976E8, 24) && SQUAD_BYTE(D_801976DC, 24) == 7)
            RESULT = 2;
        else if (FIELD(int, 0x6060) < FIELD(int, 0x6064))
            RESULT = 0;
        else if (FIELD(int, 0x6064) < FIELD(int, 0x6060))
            RESULT = 1;
        else
            RESULT = 2;
        if (FIELD(u16, 0x606A) & 0x400)
            RESULT = 1;
        if (FIELD(u8, 0x6087)) {
            if (FIELD(u8, 0x6087) == 1) RESULT = 1;
            if (FIELD(u8, 0x6087) == 2) RESULT = 0;
            if (FIELD(u8, 0x6087) == 3) RESULT = 0;
        }
        if (!RESULT) {
            int soldiers;
            BattleRosterRecord *commander;
            legion = func_002247CC(0);
            commander = battle_roster_find_first_side_zero_with_flag_9();
            if (D_801976DC < 30) {
                int unity = SQUAD_BYTE(D_801976DC, 12) + 5;
                if (unity >= 100) unity = 99;
                SQUAD_BYTE(D_801976DC, 12) = unity;
            }
            if (!battle_actor_is_absent_or_has_flag_0(commander) && !battle_actor_has_flag_1(commander) &&
                !func_0020BF7C() && !func_0020BF8C() && !func_0020BF6C() &&
                (!legion || legion[2] != D_801976DC)) {
                soldiers = 0;
                for (index = 0; index < 20; index++) {
                    actor = battle_roster_lookup_actor(index);
                    if (battle_actor_is_side_zero(actor) && !battle_actor_is_absent_or_has_flag_0(actor) &&
                        !battle_actor_has_flag_1(actor) && battle_actor_secondary_class_is_one(actor))
                        soldiers += func_0020D444(actor->hp, actor->max_hp);
                }
                soldiers *= 2;
                if (func_0020F9AC(24))
                    soldiers *= 2;
                D_80193BC0[commander->member_index].field_37 += soldiers;
            }
        }
        func_0020BD5C(5);
        return;
    }
    FIELD(u8, 0x6044) = state;
    FIELD(int, 0x6048) = 0;
}
