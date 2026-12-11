#include "game/ovl16_task.h"
#include "game/ovl04_window_records.h"
#include "game/class_field_lookups.h"
#include "game/combat_selector.h"
#include "game/sound_channel_table.h"
#include "game/sound_channel_services.h"
#include "game/battle_roster_record.h"

typedef struct {
    Task27 *menu;
    Task27 *scroll;
} MenuChildren;

typedef struct {
    BattleRosterRecord *base;
    BattleRosterRecord *target;
    u8 source[2];
    u8 destination[2];
    s16 code;
} Effect;

extern s32 D_8022C5C8, D_8022D0E4, D_80196A6C[];
extern s16 D_8022C880[];
extern u8 D_800EB0B0[], D_800EB1F0[], *D_801CE8BC;
extern BattleRosterRecord *D_8022D134[];
extern u8 *D_8022D150[];
extern char D_8022D0D0[], D_8022CBA0[];
extern const u8 *D_8018F500;
extern char *D_8018F504;
extern int sprintf(char *, const char *, ...);
Task27 *func_00280D28(void);
Task27 *func_00280398(void);
s16 func_002803B8(void *);
void *battle_roster_lookup_actor(u32);
s32 func_0005c110(s32);
void func_0005c090(s32, s32);
void func_0027AF88(s16, s16 *);
void func_0027FAFC(s16);
s32 func_0027F968(void);
void func_001F114C(void *);
void func_0025FC94(s32, u8 *, u8 *, u8 *);

static inline s16 menu_message(Task27 *task)
{
    s16 message = func_0027CFD4((Find27 *)task);
    if (message == 0) return 0;
    switch (message) {
    case 0x109:
        task->state = 0x102;
        return 0x102;
    case 0x10C:
        task->state = 0x103;
        return 0;
    case 0x10D:
        task->state = 0x103;
        return 0;
    case 0x10A:
        task->state = 0x106;
        return 0x11A;
    case 0x10B:
        task->state = 0x106;
        return 0x106;
    }
    return message;
}

static inline s16 scroll_message(Task27 *task, s16 next)
{
    s16 message = func_0027CFD4((Find27 *)task);
    if (message == 0) return 0;
    if (message == 0x105) {
        task->state = next;
        return 1;
    }
    return message;
}

static inline int has_marked_actor(void)
{
    s16 index;
    for (index = 0; index < 20; index++) {
        BattleRosterRecord *actor = battle_roster_lookup_actor(index);
        if (actor) {
            if (!actor->hp) return 1;
            if (actor->battle_flags & 2) return 1;
        }
    }
    return 0;
}

static inline void show_text(u8 window, u16 message, s16 *rect)
{
    func_0027AF88(0, rect);
    D_8022D0E4 = func_0027ADD4(window, message, (u16)rect[0], (u16)rect[1],
                               (u16)rect[2], (u16)rect[3], 0xB6, 0, 0);
}

static inline s16 text_finished(u8 window)
{
    if ((u8)func_000fa314(window) == 1) return 1;
    if ((u8)func_000fa314(window) == 3) return 1;
    return 0;
}

static inline void wait_for(Task27 *task, s16 delay, s16 next)
{
    task->hE = delay;
    task->hC = next;
    task->state = 0;
}

#define CHILD_FIELD(type, child, offset) (*(type *)((u8 *)(child) + (offset)))

static inline void select_children(s32 selector)
{
    s16 index;
    for (index = 0; (u16)index < 3; index++) {
        u8 *child = ((BattleRosterRecord *)(D_801CE8BC + 0x1C4))->primary_children[index];
        if (child) func_001F0E64((Func001F0E64Record *)(child + 0x44), selector);
    }
}

static inline void init_alpha_steps(Effect *effect)
{
    u32 index;
    BattleRosterRecord *actor;
    {
        BattleRosterRecord *target = effect->target;
        CHILD_FIELD(s32, target, 0x8C) = CHILD_FIELD(s32, target, 0x84);
    }
    actor = effect->target;
    for (index = 0; index < 3; index++) {
        if (actor->primary_children[index]) {
            CHILD_FIELD(s32, actor->primary_children[index], 0x94) = 255 / CHILD_FIELD(s32, actor, 0x84);
        }
    }
}

typedef struct {
    u8 prefix[0x1C4];
    BattleRosterRecord first;
    BattleRosterRecord members[5];
} SceneRows;

static inline void start_effect(Effect *effect, Task27 *menu, Task27 *task)
{
    u32 index;
    BattleRosterRecord *actor;
    s16 slot = func_002803B8(menu);
    SceneRows *scene = (SceneRows *)D_801CE8BC;
    effect->source[0] = 0;
    effect->source[1] = 255;
    effect->destination[0] = slot + 1;
    effect->destination[1] = 255;
    effect->base = &scene->first;
    effect->target = (BattleRosterRecord *)((u32)((s16)slot * (s32)sizeof(BattleRosterRecord)) + (u32)scene + 0x2BC);
    if ((s16)func_0027A23C(slot) == 2) {
        effect->code = 0x85;
        CHILD_FIELD(s32, effect->target, 0x84) = 5;
        task->state = 0x12D;
    } else {
        effect->code = 0x86;
        CHILD_FIELD(s32, effect->target, 0x84) = 50;
        task->state = 0x12C;
    }
    init_alpha_steps(effect);
    actor = effect->base;
    for (index = 0; index < 3; index++) {
        if (actor->primary_children[index] && CHILD_FIELD(s16, actor->primary_children[index], 0x34) != 255) {
            CHILD_FIELD(s16, actor->primary_children[index], 0x34) = 255;
            CHILD_FIELD(s16, actor->secondary_children[index], 0x34) = 63;
        }
    }
    func_0025FC94(effect->code, effect->source, effect->destination, 0);
}

static inline s16 advance_effect(BattleRosterRecord *actor)
{
    u32 index;
    for (index = 0; index < 3U; index++) {
        u8 *child = actor->primary_children[index];
        u8 *peer = actor->secondary_children[index];
        if (child) {
            s16 alpha = CHILD_FIELD(s16, child, 0x34);
            if (alpha != 255) {
                alpha += CHILD_FIELD(s32, child, 0x94);
                CHILD_FIELD(s16, child, 0x34) = alpha;
                CHILD_FIELD(s16, peer, 0x34) = (s16)alpha / 4;
                if (CHILD_FIELD(s16, child, 0x34) > 255) {
                    CHILD_FIELD(s16, child, 0x34) = 255;
                    CHILD_FIELD(s16, peer, 0x34) = 63;
                }
            }
        }
    }
    if (--CHILD_FIELD(s32, actor, 0x84) <= 0) return 1;
    return 0;
}

s32 func_0027B8C0(u16 message, Task27 *task)
{
    MenuChildren *children = (MenuChildren *)((u8 *)task + 0x18);
    s16 rect[4];
    s16 result;
    s16 slot;
    s16 index;
    Effect *effect;
    switch (message) {
    case 0x11:
        func_0027CF50(task);
        break;
    case 0x10:
        *(s16 **)task->unk00 = D_8022C880;
        func_800EA6B0((SoundChannel *)D_800EB0B0, 55, 10);
        children->menu = 0;
        children->scroll = 0;
        func_000fa56c();
        children->scroll = func_00280D28();
        task->state = 0x100;
        break;
    case 0x100:
        if (scroll_message(children->scroll, 0x105)) {
            children->menu = func_00280398();
            wait_for(task, 21, 0x12F);
        }
        break;
    case 0x103:
        if (has_marked_actor()) wait_for(task, 12, 0x111);
        else if (!func_0005c110(19)) wait_for(task, 12, 0x10D);
        else wait_for(task, 12, 0x118);
        break;
    case 0x104:
        result = menu_message(children->menu);
        if (result) task->state = result;
        break;
    case 0x102:
        if (scroll_message(children->scroll, 0x105)) task->state = 0x105;
        break;
    case 0x105:
        result = menu_message(children->menu);
        if (result) wait_for(task, 12, result);
        break;
    case 0x106:
        scroll_message(children->scroll, 0x102);
        task->state = 0x101;
        break;
    case 0x101:
        if (scroll_message(children->scroll, 0x105)) task->state = 0x11F;
        break;
    case 0x109:
        show_text(0, 0, rect);
        task->state = 0x10A;
        /* Fall through. */
    case 0x10A:
        if (text_finished(0)) task->state = 0x10B;
        break;
    case 0x10B:
        show_text(0, 1, rect);
        task->state = 0x10C;
        /* Fall through. */
    case 0x10C:
        if (text_finished(0)) task->state = 0x103;
        break;
    case 0x10D:
        show_text(0, 2, rect);
        task->state = 0x10E;
        /* Fall through. */
    case 0x10E:
        if (text_finished(0)) task->state = 0x130;
        break;
    case 0x10F:
        show_text(0, 9, rect);
        task->state = 0x110;
        /* Fall through. */
    case 0x110:
        if (text_finished(0)) {
            menu_message(children->menu);
            task->state = 0x105;
        }
        break;
    case 0x111:
        show_text(0, 3, rect);
        task->state = 0x112;
        /* Fall through. */
    case 0x112:
        if ((u8)func_000fa314(0) == 2) {
            func_0027FAFC(1);
            task->state = 0x113;
        }
        break;
    case 0x113:
        D_8022C5C8 = (s16)func_0027F968();
        if (D_8022C5C8) wait_for(task, 9, 0x114);
        break;
    case 0x114:
        g_state_slot_records[D_8022D0E4].unk8A |= 2;
        task->state = 0x115;
        break;
    case 0x115:
        if (text_finished(0)) {
            if (D_8022C5C8 == 1) task->state = 0x116;
            else if (D_8022C5C8 == 2) task->state = 0x128;
        }
        break;
    case 0x116:
        show_text(0, 6, rect);
        task->state = 0x117;
        /* Fall through. */
    case 0x117:
        if (text_finished(0)) {
            scroll_message(children->scroll, 0x104);
            task->state = 0x104;
        }
        break;
    case 0x118:
        show_text(0, 4, rect);
        task->state = 0x119;
        /* Fall through. */
    case 0x119:
        if (text_finished(0)) task->state = 0x128;
        break;
    case 0x11A:
        slot = func_002803B8(children->menu);
        sprintf(D_8022D0D0, D_8022CBA0, (s16)func_0027A0BC(slot));
        D_8018F500 = D_8022D134[slot]->secondary_class_id.word == 1 ? class_get_name(1, 1) : D_8022D150[slot];
        D_8018F504 = D_8022D0D0;
        show_text(1, 10, rect);
        task->state = 0x11B;
        /* Fall through. */
    case 0x11B:
        if ((u8)func_000fa314(1) == 2) {
            func_0027FAFC(0);
            task->state = 0x11C;
        }
        break;
    case 0x11C:
        D_8022C5C8 = (s16)func_0027F968();
        if (D_8022C5C8) wait_for(task, 9, 0x11D);
        break;
    case 0x11D:
        g_state_slot_records[D_8022D0E4].unk8A |= 2;
        task->state = 0x11E;
        break;
    case 0x11E:
        if (text_finished(1)) {
            if (D_8022C5C8 == 1) task->state = 0x121;
            else if (D_8022C5C8 == 2) task->state = 0x104;
        }
        break;
    case 0x11F:
        if (scroll_message(children->scroll, 0x105)) {
            show_text(1, 7, rect);
            task->state = 0x120;
        }
        break;
    case 0x120:
        if (text_finished(1)) task->state = 0x128;
        break;
    case 0x121:
        show_text(0, 11, rect);
        task->state = 0x122;
        /* Fall through. */
    case 0x122:
        if (text_finished(0)) {
            slot = func_002803B8(children->menu);
            { s32 *balance = D_80196A6C; *balance = *balance - func_0027A0BC(slot); }
            if ((s16)func_0027A23C(slot) == 2) task->state = 0x124; else task->state = 0x123;
        }
        break;
    case 0x124:
        show_text(1, 13, rect);
        task->state = 0x125;
        break;
    case 0x123:
        show_text(1, 12, rect);
        task->state = 0x125;
        break;
    case 0x125:
        if (text_finished(1)) {
            select_children(40);
            wait_for(task, 42, 0x12A);
        }
        break;
    case 0x126:
        show_text(1, 14, rect);
        task->state = 0x127;
        /* Fall through. */
    case 0x127:
        if (text_finished(1)) {
            select_children(0);
            for (index = 0; index < 90; index++) func_001F114C(D_801CE8BC + 0x1C4);
            if (has_marked_actor()) task->state = 0x104; else task->state = 0x106;
        }
        break;
    case 0x128:
        if (!func_0005c110(19)) {
            task->state = 0x10D;
            break;
        }
        show_text(1, 5, rect);
        task->state = 0x129;
        /* Fall through. */
    case 0x129:
        if (text_finished(1)) wait_for(task, 9, 0x130);
        break;
    case 0x12A:
        func_0003fb94((SoundChannel *)D_800EB1F0, 0x2DD);
        wait_for(task, 24, 0x12B);
        break;
    case 0x12B:
        effect = (Effect *)((u8 *)D_8022C5C0 + 0x28);
        start_effect(effect, children->menu, task);
        break;
    case 0x12C: wait_for(task, 75, 0x12E); break;
    case 0x12D: wait_for(task, 48, 0x12E); break;
    case 0x12E:
        effect = (Effect *)((u8 *)D_8022C5C0 + 0x28);
        slot = func_002803B8(children->menu);
        if (advance_effect(effect->target)) {
            func_0027A320(slot);
            wait_for(task, 30, 0x126);
        }
        break;
    case 0x107:
        func_0005c090(19, 1);
        if (children->menu) children->menu->state = 0x108;
        func_000fa56c();
        task->state = 0x108;
        break;
    case 0x108: task->state = 0x11; break;
    case 0x12F:
    case 0x130: break;
    }
    return 0;
}
