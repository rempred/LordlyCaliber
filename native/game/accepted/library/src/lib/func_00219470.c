#include "game/battle_record_flag.h"
#include "game/battle_roster_record.h"
#include "game/character_record.h"

extern u8 *D_801CE8BC;
extern u16 D_800E79B0;
void *battle_roster_lookup_actor(unsigned index);
int func_002190AC(BattleRosterRecord *actor);
int func_0020BF7C(void);
int func_0020BF8C(void);
void func_002333B4(void);
void func_0021C140(void *actor);
void func_0021C074(void *actor);
void func_002267A8(void *actor, int kind, int amount);
void func_0020BD5C(int state);

void func_00219470(void)
{
    int index, messages, xp;
    BattleRosterRecord *actor;
    u8 *context;

    switch (*(unsigned *)(D_801CE8BC + 0x6048)) {
    case 0:
        messages = 0;
        func_002333B4();
        for (index = 0; index < 20; index++) {
            actor = battle_roster_lookup_actor(index);
            if (battle_actor_is_absent_or_has_flag_0(actor) || battle_actor_is_side_one(actor))
                continue;
            if (battle_actor_has_flag_1(actor) || actor->alignment == actor->reference_alignment)
                actor->alignment = actor->reference_alignment;
            else {
                func_002267A8(actor, actor->alignment < actor->reference_alignment ? 16 : 15, 0);
                messages++;
            }
        }
        goto advance;
    case 2:
        messages = 0;
        if ((func_0020BF7C() || func_0020BF8C()) && *(u16 *)(D_801CE8BC + 0x6068))
            goto advance;
        for (index = 0; index < 20; index++) {
            BattleRosterRecord *member = battle_roster_lookup_actor(index);
            if (battle_actor_is_absent_or_has_flag_0(member) || battle_actor_is_side_one(member))
                continue;
            xp = func_002190AC(member);
            if (xp) {
                func_002267A8(member, 17, xp);
                messages++;
                member->experience += xp;
            }
        }
        goto advance;
    case 4:
        messages = 0;
        for (index = 0; index < 20; index++) {
            actor = battle_roster_lookup_actor(index);
            if (battle_actor_is_absent_or_has_flag_0(actor) || battle_actor_is_side_one(actor) ||
                battle_actor_secondary_class_is_one(actor) || actor->experience < 100)
                continue;
            actor->experience = 0;
            func_0021C140(actor);
            messages++;
            character_apply_level_up(&D_80193BC0[actor->member_index].record);
            func_0021C074(actor);
            func_002267A8(actor, 12, 0);
        }
advance:
        {
            u8 *result = D_801CE8BC;
            unsigned state = *(unsigned *)(result + 0x6048);
            *(int *)(result + 0x6050) = 0;
            *(unsigned *)(result + 0x6048) = state + 1;
            if (!messages)
                *(unsigned *)(result + 0x6048) = state + 2;
        }
        return;
    case 1:
    case 3:
    case 5:
        context = D_801CE8BC;
        if ((*(int *)(context + 0x6050))++ >= 27 || D_800E79B0)
            (*(unsigned *)(context + 0x6048))++;
        return;
    default:
        func_0020BD5C(8);
        return;
    }
}
